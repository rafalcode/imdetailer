/* imdm3: IMage Detailer Manual (Needs conft focus point file - 3 subimages, Top left. top right, bottom strip)
 * Takes from imdac3.c */
#include<math.h>
#include<stdlib.h>
#include<stdio.h>
#include<time.h>
#include<sys/stat.h>
#include<cairo/cairo.h>
#include<cairo/cairo-pdf.h>
#include<cairo_jpg.h>
#include<pango/pangocairo.h>
#include<libexif/exif-data.h>

// we will save to a landscape sized PNG on which img2pdf can then run
// for an efficiently sized 
// #define WPDF 842.
// #define HPDF 595.
#define THROWAWAYMEMSZ 64 // how many bytes to use for for strings which are usually going to be short.
#define WPDF 800
#define HPDF 600
#define IRF 0.25 // image reduction section fraction: x fraction of 
#define LWI 0 //landscape width index (0 or 1)
#define LHI 1
#define PWI LHI
#define PHI LWI
#define LST 2 // line stroke width

// colours for text both, now fg white and text is black noce and simple
#define BGTB #000000
#define FGTB #FFFFFF

#define DBG

#define GBUF 4
#define CONDREALLOC(x, b, c, a, t, a2, t2); \
    if((x)>=((b)-1)) { \
        (b) += (c); \
        (a)=realloc((a), (b)*sizeof(t)); \
        (a2)=realloc((a2), (b)*sizeof(t2)); \
        for(i=((b)-(c));i<(b);++i) { \
            ((a)[i]) = NULL; \
            ((a2)[i]) = 0; \
        } \
    }

typedef struct /* cf_t: colour float type */
{
    float r, g, b;
} cf_t;

typedef struct /* rpla_t: rectanglemetn placement type xy and top left pos, w and h width and height. */
{
    float x,y;
    float w,h;
    float lm, rm; // left marg and right margin
} rpla_t;

typedef struct /* larr_t line array struct */
{
    char **l;
    size_t *lz;
    int lbf;
    int asz;
} larr_t;

larr_t *slurplines(char *fn)
{
    FILE *stream;
    // char *line = NULL;
    size_t len = 0;
    int i;

    stream = fopen(fn, "r");
    if (stream == NULL) {
        perror("fopen");
        exit(EXIT_FAILURE);
    }

    larr_t *la=malloc(sizeof(larr_t));
    la->lbf=GBUF;
    la->asz=0;
    la->l=malloc(la->lbf*sizeof(char*)); // does need this, yes, though later it won't be free'd
    la->lz=malloc(la->lbf*sizeof(size_t)); // does need this, yes, though later it won't be free'd
    for(i=0;i<la->lbf;++i) {
        la->lz[i]=0;
        la->l[i]=NULL;
    }

    while ((la->lz[la->asz] = getline(la->l+la->asz, &len, stream)) != -1) {
        // nread is number of returned characters
        CONDREALLOC(la->asz, la->lbf, GBUF, la->l, char*, la->lz, size_t);
        // printf("Retrieved line of length (returned val method): %zu\n", nread);
        // printf("Retrieved line of length (strlen method): %zu\n", strlen(line));
        // fwrite(line, nread, 1, stdout);
        if(la->l[la->asz][la->lz[la->asz]-1]=='\n') // check the newline
            la->l[la->asz][la->lz[la->asz]-1]='\0'; // smash the newline, of course you could save a byte and reallocate, etc. etc.
        la->asz++;
    }

    /* now to see if normalise works */
    for(i=la->asz;i<la->lbf;++i)
        free(la->l[i]);
    la->l=realloc(la->l, la->asz*sizeof(char*)); // normalize
    la->lz=realloc(la->lz, la->asz*sizeof(size_t)); // normalize

    /* Ok that's it */
    fclose(stream);
    return la;
}

void convert_date(const char *input_date, char *output_date, char *otime)
{
    struct tm tm;
    
    // Initialize tm structure to zero
    memset(&tm, 0, sizeof(struct tm));
    tm.tm_isdst = -1; // let mktime() work out summer time, otherwise the day can come out one too early
    
    // Parse the input date string "YYYY:MM:DD"
    sscanf(input_date, "%d:%d:%d %63s", &tm.tm_year, &tm.tm_mon, &tm.tm_mday, otime);
    
    // Adjust the year and month to fit the tm structure
    tm.tm_year -= 1900; // tm_year is years since 1900
    tm.tm_mon -= 1;     // tm_mon is 0-11

    // Convert to time_t to update the tm_wday field .. i.e. get the right named day.
    mktime(&tm);

    // Format the date into "named-day named-month year"
    strftime(output_date, THROWAWAYMEMSZ, "%a %d %b %Y", &tm);

    // Print the result
    printf("Converted date: %s\n", output_date);
}

void convert_date2(const char *input_date, char *output_date, char *otime)
{
    printf("%s\n", input_date); 
    struct tm tm;
    
    // Initialize tm structure to zero
    memset(&tm, 0, sizeof(struct tm));
    tm.tm_isdst = -1; // let mktime() work out summer time, otherwise the day can come out one too early
    
    // Parse the input date string "YYYY:MM:DD"
    sscanf(input_date, "%d-%d-%d %s", &tm.tm_year, &tm.tm_mon, &tm.tm_mday, otime);
    
    // Adjust the year and month to fit the tm structure
    tm.tm_year -= 1900; // tm_year is years since 1900
    tm.tm_mon -= 1;     // tm_mon is 0-11

    // Convert to time_t to update the tm_wday field .. i.e. get the right named day.
    mktime(&tm);

    // Format the date into "named-day named-month year"
    strftime(output_date, THROWAWAYMEMSZ, "%a %d %b %Y", &tm);

    // Print the result
    printf("Converted date: %s\n", output_date);
}

char* get_datetime_field(ExifData *ed)
{
    char *datetime = NULL;

    // Function to extract DateTime from an ExifEntry
    void extract_datetime(ExifEntry *entry, void *user_data) {
        if (entry->tag == EXIF_TAG_DATE_TIME) {
            char buf[1024];
            exif_entry_get_value(entry, buf, sizeof(buf));
            if (*buf) {
                datetime = strdup(buf); // Duplicate the string to store it
            }
        }
    }

    // Function to iterate over ExifContent and apply the extraction function
    void foreach_content(ExifContent *content, void *user_data) {
        exif_content_foreach_entry(content, extract_datetime, user_data);
    }

    // Iterate over all Exif content and extract the DateTime field
    exif_data_foreach_content(ed, foreach_content, NULL);

    return datetime; // Return the extracted DateTime string
}

void hc2f(cf_t *rgb, char *hstr) /* hex colour string to cf_t. Note: despite name it also handle decimetal rgb triples */
{
    size_t slen=strlen(hstr);
    char hxw[3]={'\0'};
    if((slen == 7) & (hstr[0] == '#')) { // it's hex then.
        hxw[0]=hstr[1]; hxw[1]=hstr[2];
        rgb->r=(float)strtol(hxw, NULL, 16)/255.;
        hxw[0]=hstr[3]; hxw[1]=hstr[4];
        rgb->g=(float)strtol(hxw, NULL, 16)/255.;
        hxw[0]=hstr[5]; hxw[1]=hstr[6];
        rgb->b=(float)strtol(hxw, NULL, 16)/255.;
        return;
    }

    char t=',';
	char *tk=strtok(hstr, &t);
	if(!tk) {
		printf("It appears this colour string is neither a hex nor a comma delimited rgb string.\n"); 
        exit(EXIT_FAILURE);
	}
    rgb->r=atof(tk)/255.;

	tk=strtok(NULL, &t);
    rgb->g=atof(tk)/255.;

	tk=strtok(NULL, &t);
    rgb->b=atof(tk)/255.;

    return;
}

void lay00(cairo_t *cr, rpla_t *r, char *tstr)
{
    /* OK, over to pango, first creat out layout, it's linked to the cairo context context */
	PangoLayout *playout = pango_cairo_create_layout(cr);

    /* select font */
	PangoFontDescription *desc= pango_font_description_from_string("FS Albert 16");
    if(desc == NULL) {
	    printf("Failed: pango_font_description_from_string() came back NULL\n");
        exit(EXIT_FAILURE);
    }
	pango_layout_set_font_description(playout, desc);

    PangoAttrList *attlst;
    char *parstr=calloc(256, sizeof(char)); // the actual text to show.
    pango_parse_markup(tstr, -1, '\0', &attlst, &parstr, NULL, NULL);

	/* this next one important, the -1 is for free run of text, no wrapping width is appliedi, the NUL termination is all that is needed. */
	pango_layout_set_text(playout, parstr, -1);
    pango_layout_set_attributes(playout, attlst);
    // pango_layout_set_line_spacing(playout, 0.5);

    printf("rect is at x:%2.2f y:%2.2f, w:%2.2f h:%2.2f\n", r->x, r->y, r->w, r->h); 

    // findout what's gone on, so far.
    PangoRectangle inkrect;
    PangoRectangle logirect;
    pango_layout_get_pixel_extents(playout, &inkrect, &logirect);
    int bl = pango_layout_get_baseline(playout);
    int ourscale;
    printf("baseline=%i\n", bl); 
#ifdef DBG
    printf("inkrect(pangus) x:%i/y:%i/w:%i/h:%i\n", inkrect.x, inkrect.y, inkrect.width, inkrect.height); 
    printf("logirect(pangus) x:%i/y:%i/w:%i/h:%i\n", logirect.x, logirect.y, logirect.width, logirect.height); 
#endif
    float hspa=r->w-r->rm-r->lm-(float)logirect.width;
    float vspa=r->h-(float)logirect.height;
    printf("hspa and vspa for the text without wrapping:\n"); 
    printf("hspa:%2.2f;vpsa:%2.2f\n", hspa, vspa); 

    if(hspa <.0) {
#ifdef DBG
#endif
        printf("pang_scale=%i\n", PANGO_SCALE); // it's 1024
        ourscale=(int)(r->w-r->rm-r->lm)*PANGO_SCALE;
        pango_layout_set_width(playout, (int)(r->w-r->rm-r->lm)*PANGO_SCALE); // very bizarre integer hereis like in the 100K's! How can that be a width?
        printf("Using pango_layout_set_width() to set layout to width (must be an int) %i\n", ourscale);
        pango_layout_get_pixel_extents(playout, &inkrect, &logirect);
        printf("new inkrect(pangus) x:%i/y:%i/w:%i/h:%i\n", inkrect.x, inkrect.y, inkrect.width, inkrect.height); 
        printf("new logirect(pangus) x:%i/y:%i/w:%i/h:%i\n", logirect.x, logirect.y, logirect.width, logirect.height); 
        hspa=.0;
        vspa=r->h-(float)logirect.height;
    }

    // check for vert space overshoot. You have to look at reducing font size for this though.
    if(vspa <.0)
        printf("layout does not fit vertically.\n"); 
#ifdef DBG
    printf("Space after placement =x:%2.2f y:%2.2f\n", hspa, vspa); 
#endif

    // cairo_move_to (cr, fiddle_lmar+r.x+hspa/2., r.y+vspa/2.);
    cairo_move_to (cr, r->lm+r->x+hspa/2., 0);

    printf("cr move to %2.2f, %i\n", r->x+r->lm, 0);
	pango_cairo_update_layout(cr, playout); /* if the target surface or transformation properties of the cairo instance have changed, update the pango layout to reflect this */

    pango_layout_set_alignment(playout, PANGO_ALIGN_LEFT);
    printf("PangoAlignment = %i (0 for LEFT , 1 for CENT 2 for RIGHT)\n", pango_layout_get_alignment(playout));

	pango_cairo_layout_path(cr, playout); // draw the pango layout onto the cairo surface
	g_object_unref(playout);	// free the layout
    free(parstr);
	pango_font_description_free(desc);
}

void prtusage(char *progname)
{
    printf("this is %s, an imagedetailer program, which create an output PNG file with three sections:\n", progname);
    printf("On top left, a reduced version of the entire image 2) top right, some useful text annotations 3) bottom strip the details surrounding focuspoint defined in conft file\n");
    printf("Please give 1 argument: rootname (no extension  nor postfix) of input JPG and conft file.\n");
    printf("Basically the program will conern it self with adding \".jpg\" and \".conft\" to it and both thosse files need to of course exist\n");
}



int main (int argc, char *argv[])
{
    
    if(argc!=2) {
        prtusage(argv[0]);
        exit(EXIT_FAILURE);
    }

    float owh[2]={WPDF, HPDF}; // owh is for landscape width height. i.e. owh[0] is width,
    // so, when you see owh[0] being used for height, you should conclude that portrait is being used.
    float hpdfw=WPDF*IRF; // half PDF width
    float hpdfh=HPDF*IRF;
    printf("Top-left space into which image will be reduced is %2.2fx%2.2f\n", hpdfw, hpdfh);

    //define output name, postfix it with imda.png!
    char *outname=calloc(strlen(argv[1])+16, sizeof(char));
    sprintf(outname, "%s_imdm.png", argv[1]);

    // sort out input jpg and conft from the argument (which is only a rootname).
    char *ijpg=calloc(strlen(argv[1])+16, sizeof(char));
    sprintf(ijpg, "%s.jpg", argv[1]);
    char *iconft=calloc(strlen(argv[1])+16, sizeof(char));
    sprintf(iconft, "%s.conft", argv[1]);
    printf("ijpg: %s iconft: %s\n", ijpg, iconft); 

    larr_t *la=slurplines(iconft);
#ifdef DBG
    printf("how many text lines? i.e. asz:%i\n", la->asz); 
#endif
    if(la->asz!=2) {
        printf("Sorry but the conft file how many text lines? i.e. asz:%i\n", la->asz); 
        exit(EXIT_FAILURE);
    }
    // for(i=0;i<la->asz;i++)
    //     printf("%2.2f\n", atof(la->l[i]));

    // let's look at EXIF DateTime
    ExifData *ed = exif_data_new_from_file(ijpg);
    if (!ed) // not fatal: plenty of images have had their Exif data stripped.
        printf("No Exif data in file %s\n", argv[1]);

    char *datetime = ed ? get_datetime_field(ed) : NULL;
    if (datetime) {
        printf("DateTime: %s\n", datetime);
    } else {
        printf("DateTime field not found.\n");
    }

    if(ed)
        exif_data_unref(ed);

    // OK let's take a look at input file
	struct stat ifsta;
	if(stat(ijpg, &ifsta) == -1) {
		fprintf(stderr,"Can't stat the input file %s", ijpg);
		exit(EXIT_FAILURE);
	}
	struct stat icsta;
	if(stat(iconft, &icsta) == -1) {
		fprintf(stderr,"Can't stat the input file %s", iconft);
		exit(EXIT_FAILURE);
    }

    struct tm *mtime = localtime(&ifsta.st_mtime);
    if (mtime == NULL) {
        perror("localtime");
        exit(EXIT_FAILURE);
    }

    // Create a buffer to hold the formatted time string
    char *mtime_str=calloc(THROWAWAYMEMSZ, sizeof(char));
    if (strftime(mtime_str, THROWAWAYMEMSZ, "%Y-%m-%d %H:%M:%S", mtime) == 0) {
        fprintf(stderr, "strftime returned 0");
        exit(EXIT_FAILURE);
    }
    char *ofdate=calloc(THROWAWAYMEMSZ, sizeof(char));
    char *oftime=calloc(THROWAWAYMEMSZ, sizeof(char));
    convert_date2(mtime_str, ofdate, oftime);

    // our surf0, this will be used as a source.
    cairo_surface_t *surf0 = cairo_image_surface_create_from_jpeg(ijpg);
    if(cairo_surface_status(surf0) != CAIRO_STATUS_SUCCESS) {
        fprintf(stderr, "Can't read %s as a JPEG: %s\n", ijpg, cairo_status_to_string(cairo_surface_status(surf0)));
        exit(EXIT_FAILURE);
    }
    int iw = cairo_image_surface_get_width (surf0); // input jpg width
    int ih = cairo_image_surface_get_height (surf0); // input jpg height
    printf("orig input image - w=%i,h=%i\n", iw, ih); 
    if(ih>iw)
        printf("Warning: Height of input is bigger than width, perhaps portrait is a better option than landscape.\n");
    // printf("- Can take a clip of %2.2f%% of original width and %2.2f%% of original height\n", 100.*hpdfw/(float)w, 100.*hpdfh/(float)h);

    printf("Amount of times true image width exceeds IRF*pdfwidth:\n"); 
    float wrfac= hpdfw/(float)iw; // width reduce factor, for landscape, this is the "deciding one".
    printf("wrfac=%2.2f\n", wrfac);
    float hsh= ih*wrfac; // height shrink. We need not do this for width, because it has to hpdfw, as we've set that way.
    printf("Reduced input image - w=%2.2f,h=%2.2f\n", hpdfw, hsh); 

    char *esc=g_markup_escape_text(ijpg, -1); // an & or < in the filename would break the markup
    char *tstr=calloc(6*THROWAWAYMEMSZ+strlen(esc), sizeof(char));
    strcat(tstr, "Imdetailing conft point for:\n");
    strcat(tstr, "<span size=\"80%\" rise=\"10pt\"><tt>"); // will work, but line distance is not so congurent
    // strcat(tstr, "<span bgcolor=\"blue\">"); // colours just won't work
    strcat(tstr, esc);
    g_free(esc);
    strcat(tstr, "</tt></span>\n");
    // strcat(tstr, "\n");
    printf("%s\n", tstr); 
    strcat(tstr, "&#8226; FilesysDateTime: ");
    strcat(tstr, ofdate);
    strcat(tstr, " ");
    strcat(tstr, oftime);
    strcat(tstr, "\n");

    strcat(tstr, "&#8226; ExifDateTime: ");
    char *odate=calloc(THROWAWAYMEMSZ, sizeof(char));
    char *otime=calloc(THROWAWAYMEMSZ, sizeof(char));
    if(datetime)
        convert_date(datetime, odate, otime);
    else
        strcpy(odate, "not available");
    strcat(tstr, odate);
    strcat(tstr, " ");
    strcat(tstr, otime);

    // ok so the text box will go to the left of this.
    rpla_t *r0=calloc(1, sizeof(rpla_t));
    r0->h=hsh;
    r0->x=hpdfw;
    r0->w=WPDF-hpdfw;
    r0->lm=r0->rm=10;

    cairo_surface_t *surf2 = cairo_image_surface_create(CAIRO_FORMAT_RGB24, owh[LWI], owh[LHI]); // landscape A4 I think
    cairo_t *cr = cairo_create(surf2);

    // set background colour of whole output image
    cairo_rectangle (cr, 0, 0, owh[LWI], owh[LHI]); /* arg explan: topleftcorner and size of shape  */
    // cairo_set_source_rgb(cr, 0yyp, 1., 0); // high blue so my eye can detect.
    cairo_set_source_rgb(cr, 0, 0, 0); // high blue so my eye can detect.
    cairo_fill (cr);

    cairo_scale(cr, wrfac, wrfac);
    cairo_set_source_surface (cr, surf0, 0, 0);
    cairo_paint(cr);

     cairo_destroy(cr);

    // now new one, so that scale is forgotten, he expects ...
    cr = cairo_create(surf2);

    cf_t *rgb=malloc(sizeof(cf_t));
   /* Rect 0: bg */
   cairo_rectangle (cr, r0->x, r0->y, r0->w, r0->h);
   cairo_set_source_rgb(cr, 1, 1, 1);
   cairo_fill(cr);

   /* Rect 0: txt */
   cairo_set_source_rgb(cr, 0, 0, 0);

   // lay0(cr, r0, la);
   lay00(cr, r0, tstr);
   cairo_fill(cr);

    // now using the r2 for the lower strip
    // Middle point
    float mpoi[2] = {atof(la->l[0]), atof(la->l[1])};
    printf(".conft-file focus point:%2.2f,%2.2f\n", mpoi[0], mpoi[1]);
    
    // the c lip rectangle.
    // lower strip
    rpla_t *r2=calloc(1, sizeof(rpla_t)); // so everything starts with zero.
    // but ... take care if point is to too close to sides.
    // the pint should remain the centre of the strip/focus piece.
    float tooleft= mpoi[0] - WPDF/2.; // minus WPDF/2 pushes to the left, if it goes over, then we know we are "too left"
    float tooright= iw - (mpoi[0] + WPDF/2.); // here we add (push) the right, and test to see if it goes over WPDF.
    if(tooleft<0) { // too left
        r2->w=mpoi[0]*2;
        r2->x=-tooleft;
        printf("tooleft is neg: %2.2f\n", tooleft); 
    } else if(tooright<0) { // too left
        r2->w=WPDF+tooright*2; // tooright is negative anyway.
        r2->x=-tooright;
        printf("tooright is neg: %2.2f\n", tooright); 
    } else {
        r2->w=WPDF;
        //  setting r2->x is not nec due to calloc
    }
    // now same for up an down. needs separate if()
    float toohigh= mpoi[1] - (HPDF-hsh)/2.;
    printf("nduge over: %2.2f\n", mpoi[1] + (HPDF-hpdfh)/2.);
    float toolow= ih - (mpoi[1] + (HPDF-hpdfh)/2.);
    printf("HPDF %2.2f hsh %2.2f\n", HPDF, hsh);
    if(toohigh<0) { // too left
        r2->h=mpoi[1]*2;
        r2->y=hsh-toohigh;
        printf("toohigh is neg: %2.2f\n", toohigh); 
    } else if(toolow<0) { // too left
        r2->h=(HPDF-hsh)+toolow*2;
        r2->y=hsh-toolow;
        printf("toolow is neg: %2.2f\n", toolow); 
    } else {
        r2->y=hsh;
        r2->h=HPDF-hsh;
    }

    printf("cairo_rect r2: x=%2.2f, y=%2.2f, w=%2.2f, h=%2.2f\n", r2->x, r2->y, r2->w, r2->h);
    cairo_rectangle(cr, r2->x, r2->y, r2->w, r2->h);
   // cairo_set_source_rgb(cr, 1., 0, .5);
   // cairo_fill(cr);
    cairo_clip(cr); // somehow, this means the rectangle is the only writeable part now.
    float clipx=mpoi[0]-r2->w/2.;
    float clipy=mpoi[1]-r2->h/2.;
    printf("clipstart x=%2.2f y=%2.2f\n", clipx, clipy);

    // Note this next one, it's operating under the clip area set before hand AND
    // there's this unusual negative direction required (mentioned breifly in the docs .. forget where.
    // In summary, righ now we are at -r2.x and -r2.y and we need to be at (surprise!) -clipx -clipy.
    cairo_set_source_surface(cr, surf0, r2->x-clipx, r2->y-clipy);
    cairo_paint (cr);
    cairo_destroy (cr);

    cr = cairo_create(surf2);
    cairo_rectangle(cr, wrfac*clipx, wrfac*clipy, wrfac*r2->w, wrfac*r2->h);
    cairo_set_source_rgb(cr, 1, 0, 0); // bright green will show contrast. Nah.. bright red always wins!
    cairo_set_line_width(cr, LST);
    cairo_stroke(cr);

    cairo_destroy (cr);
    cairo_status_t wst=cairo_surface_write_to_png(surf2, outname);
    if(wst != CAIRO_STATUS_SUCCESS) {
        fprintf(stderr, "Can't write %s: %s\n", outname, cairo_status_to_string(wst));
        exit(EXIT_FAILURE);
    }

    cairo_surface_destroy (surf2);
    cairo_surface_destroy (surf0);
    free(rgb);
    free(tstr);
    free(ofdate);
    free(oftime);
    free(odate);
    free(otime);
    free(outname);
    free(datetime); // Free the duplicated string
    free(mtime_str);
    free(r0);
    free(r2);
    free(ijpg);
    free(iconft);

    return 0;
}
