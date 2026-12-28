/* inset0: IMage Detailer Manual (Needs conft focus point file - 3 subimages, Top left. top right, bottom strip)
 * Takes from imdac3.c 
* an issue is how to retain aspect ratio
see asp0.c in cwhats. */
#include<math.h>
#include<stdlib.h>
#include<stdio.h>
#include<string.h>
#include<time.h>
#include<sys/stat.h>
#include<cairo/cairo.h>
#include<cairo/cairo-pdf.h>
#include<cairo_jpg.h>

// we will save to a landscape sized PNG on which img2pdf can then run
// for an efficiently sized 
#define WPDF 842.
#define HPDF 595.
#define WFOC 550 // focus window width
#define HFOC 300 //height
#define THROWAWAYMEMSZ 64 // how many bytes to use for for strings which are usually going to be short.
// #define WPDF 800
// #define HPDF 600
#define LST 2 // line stroke width
#define GAP 20 // minimum space between the inset and the box it magnifies: leaves room for the connecting line
#define MINSHR 50 // when making room, don't shrink the inset below this percentage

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

typedef enum /* imty_t: image type type: whether LANDSC (0) or PORTR (1) */
{
    LANDSC, PORTR
} imty_t;

typedef struct /* cf_t: colour float type */
{
    float r, g, b;
} cf_t;

typedef struct /* rpla_t: rectanglemetn placement type xy and top left pos, w and h width and height. */
{
    double x,y;
    double w,h;
    double lm, rm; // left marg and right margin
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

double clampd(double v, double lo, double hi) /* keep v between lo and hi */
{
    if(v>hi)
        v=hi;
    return (v<lo) ? lo : v;
}

/* where in the original (iw x ih) the detail of size w x h starts, and the box that it makes on the reduced image */
void srcbox(rpla_t *b, float *mpoi, double w, double h, int iw, int ih, double wrfac, double *px, double *py)
{
    *px=clampd(mpoi[0]-w/2., 0, iw-w);
    *py=clampd(mpoi[1]-h/2., 0, ih-h);
    b->x=wrfac*(*px);
    b->y=wrfac*(*py);
    b->w=wrfac*w;
    b->h=wrfac*h;
}

/* do the two rectangles come closer than gap to each other? */
int tooclose(rpla_t *a, rpla_t *b, double gap)
{
    return (a->x < b->x+b->w+gap) && (b->x < a->x+a->w+gap) && (a->y < b->y+b->h+gap) && (b->y < a->y+a->h+gap);
}

/* Move the inset r off the box it magnifies, with the smallest move that stays on the cw x ch canvas.
 * If there's no room at full size, it is cropped bit by bit (the detail remains at full resolution).
 * Returns 0 if there's no room even so, in which case r is untouched. */
int moveclear(rpla_t *r, float *mpoi, int iw, int ih, double wrfac, double cw, double ch)
{
    int pc, side;
    double px, py, d, bestd=-1;
    rpla_t b={0}, t, best=*r;

    srcbox(&b, mpoi, r->w, r->h, iw, ih, wrfac, &px, &py);
    if(!tooclose(r, &b, GAP))
        return 1;

    for(pc=100; (pc>=MINSHR) && (bestd<0); pc-=2) {
        for(side=0; side<4; ++side) { // left, right, above, below
            t=*r;
            if(side<2)
                t.w=r->w*pc/100.;
            else
                t.h=r->h*pc/100.;
            srcbox(&b, mpoi, t.w, t.h, iw, ih, wrfac, &px, &py); // smaller inset, smaller box.
            switch(side) {
                case 0: t.x=b.x-GAP-t.w; break;
                case 1: t.x=b.x+b.w+GAP; break;
                case 2: t.y=b.y-GAP-t.h; break;
                case 3: t.y=b.y+b.h+GAP; break;
            }
            if((t.x<LST/2.) || (t.y<LST/2.) || (t.x+t.w>cw-LST/2.) || (t.y+t.h>ch-LST/2.))
                continue;
            d=fabs(t.x+t.w/2.-r->x-r->w/2.)+fabs(t.y+t.h/2.-r->y-r->h/2.);
            if((bestd<0) || (d<bestd)) {
                bestd=d;
                best=t;
            }
        }
    }
    *r=best;
    return bestd>=0;
}

/* One axis of the connecting line, a and b being start positions, and al and bl lengths.
 * If separated on this axis, join the facing edges, otherwise go through the middle of the shared stretch. */
void joinaxis(double a, double al, double b, double bl, double *pa, double *pb)
{
    if(a+al<b) {
        *pa=a+al;
        *pb=b;
    } else if(b+bl<a) {
        *pa=a;
        *pb=b+bl;
    } else
        *pa=*pb=(fmax(a, b)+fmin(a+al, b+bl))/2.;
}

void prtusage(char *progname)
{
    printf("this is %s, an imagedetailer program, it insets the detail within a reduced version of the image.\n", progname);
    printf("It requires one argument. A root file name, for which a \".jpg\" and \".conft\" need to be available.\n");
    printf("It should have one floating point number per line with 4 lines. the odd number lines are x coords. The evens, ycoords.\n");
    printf("the first pair are the centre of the region to be focused. The second, the centre of the inset region.\n");
}

int main (int argc, char *argv[])
{
    if(argc!=2) {
        prtusage(argv[0]);
        exit(EXIT_FAILURE);
    }

    // sort out input jpg and conft from the argument (which is only a rootname).
    char *ijpg=calloc(strlen(argv[1])+16, sizeof(char));
    sprintf(ijpg, "%s.jpg", argv[1]);
    char *iconft=calloc(strlen(argv[1])+16, sizeof(char));
    sprintf(iconft, "%s.conft", argv[1]);
    printf("ijpg: %s iconft: %s\n", ijpg, iconft); 
    
    // now get hte two pointsfrom the iconft 
    larr_t *la=slurplines(iconft);
#ifdef DBG
    printf("how many text lines? i.e. asz:%i\n", la->asz); 
#endif
    if(la->asz!=4) {
        printf("Sorry but the conft file how many text lines? i.e. asz:%i\n", la->asz); 
        printf("Needs to be four only.\n"); 
        exit(EXIT_FAILURE);
    }

    //define output name, postfix it with imda.png!
    char *outname=calloc(strlen(argv[1])+16, sizeof(char));
    sprintf(outname, "%s_ins0.png", argv[1]);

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

    // our surf0, this will be used as a source.
    cairo_surface_t *surf0 = cairo_image_surface_create_from_jpeg(ijpg);
    if(cairo_surface_status(surf0) != CAIRO_STATUS_SUCCESS) {
        fprintf(stderr, "Can't read %s as a JPEG: %s\n", ijpg, cairo_status_to_string(cairo_surface_status(surf0)));
        exit(EXIT_FAILURE);
    }
    int iw = cairo_image_surface_get_width (surf0); // input jpg width
    int ih = cairo_image_surface_get_height (surf0); // input jpg height
    printf("orig input image w=%i,h=%i\n", iw, ih); 
    imty_t d1=LANDSC, d2=PORTR; // what is the first dimension. The default would be landscape, whereby widht is first.

    double howm0, aspa, aspb;
    aspa=(double)iw/ih;
    aspb=(double)WPDF/HPDF;
    printf("asps: %2.6f %2.6f\n",aspa, aspb); 
    if((aspb>aspa) & (aspa>1)) {
        printf("A landscape image: height of a needs biggest reduction. Width of image a will therefore be some way less than width of image b.\n");
        howm0=(double)ih/HPDF;
    } else if((aspb<aspa) & (aspa>1)) {
        // width of image a needs biggest reduction.
        printf("A landscape image: width of image a needs biggest reduction. Height of image a will therefore be some way less than width of image b.\n");
        howm0=(double)iw/WPDF;
    } else if((aspb<aspa) & (aspa<1)) {
        printf("A portrait image: width of image a needs biggest reduction. Height of image a will therefore be some way less than width of image b.\n");
        howm0=(double)iw/WPDF;
        d2=LANDSC;
        d1=PORTR;
    } else if((aspb>aspa) & (aspa<1)) {
        printf("A portrait image: height of a needs biggest reduction. Width of image a will therefore be some way less than width of image b.\n");
        howm0=(double)ih/HPDF;
        d2=LANDSC;
        d1=PORTR;
    }

    double owr[2];
    owr[d1]=iw/howm0;
    owr[d2]=ih/howm0;
    printf("new input image w=%2.4f,h=%2.4f (asp: %2.6f).\n", owr[d1], owr[d2], owr[d1]/owr[d2]);
    printf("canvar for this is w=%2.4f,h=%2.4f\n", WPDF, HPDF);

    // it might be necessary to decrease the most reduced amount one by one in the hope the aspect ratio can not be too distorted.    

    float mpoi[2] = {atof(la->l[0]), atof(la->l[1])};
    printf(".conft-file interest point on original:%2.2f,%2.2f\n", mpoi[0], mpoi[1]);
    float mpof[2] = {atof(la->l[2]), atof(la->l[3])};
    printf(".conft-file focus point on original:%2.2f,%2.2f\n", mpof[0], mpof[1]);

    cairo_surface_t *surf2 = cairo_image_surface_create(CAIRO_FORMAT_RGB24, owr[d1], owr[d2]);
    cairo_t *cr = cairo_create(surf2);
    double wrfac=1./howm0;
    printf("wrfac=%2.6f\n", wrfac); 
    cairo_scale(cr, wrfac, wrfac);
    cairo_set_source_surface (cr, surf0, 0, 0);
    cairo_paint(cr);
    cairo_destroy(cr);

    // now new one, so that scale is forgotten, he expects ...
    cr = cairo_create(surf2);
    rpla_t *r2=calloc(1, sizeof(rpla_t)); // so everything starts with zero.
    // the inset must fit on the canvas (narrow for portraits) and can't be bigger than the original either.
    // half a line width is left on each side so that the border stays visible.
    double cw=cairo_image_surface_get_width(surf2), ch=cairo_image_surface_get_height(surf2);
    r2->w=fmin(WFOC, fmin(cw-LST, iw));
    r2->h=fmin(HFOC, fmin(ch-LST, ih));
    // centre on the requested point, but nudge back inside if it goes over an edge.
    r2->x=clampd(wrfac*mpof[0]-r2->w/2., LST/2., cw-r2->w-LST/2.);
    r2->y=clampd(wrfac*mpof[1]-r2->h/2., LST/2., ch-r2->h-LST/2.);
    int clear=moveclear(r2, mpoi, iw, ih, wrfac, cw, ch);
    if(!clear)
        printf("Warning: no room to keep the inset off the area it magnifies, they will overlap.\n");
    printf("cairo_rect r2: x=%2.2f, y=%2.2f, w=%2.2f, h=%2.2f\n", r2->x, r2->y, r2->w, r2->h);

    cairo_rectangle(cr, r2->x, r2->y, r2->w, r2->h);
    // DBG: just verify clip rectangle is OK.
    // cairo_set_source_rgb(cr, 1., 0, .5);
    // cairo_fill(cr);
    // cairo_set_line_width(cr, LST);
    // cairo_stroke_preserve(cr);
    cairo_clip(cr); // somehow, this means the rectangle is the only writeable part now.
    // OK only that clip is writeable

    // same nudging for the detail, so we never read from outside the original.
    double paintx, painty;
    rpla_t bx={0}; // the box around the detail, on the reduced image
    srcbox(&bx, mpoi, r2->w, r2->h, iw, ih, wrfac, &paintx, &painty);
    printf("paintstart x=%2.2f y=%2.2f\n", paintx, painty);
    cairo_set_source_surface(cr, surf0, r2->x-paintx, r2->y-painty);
    cairo_paint (cr);
    cairo_destroy (cr);
    
    // once again show the rectangle where poi is,
    cr = cairo_create(surf2);
    cairo_rectangle(cr, bx.x, bx.y, bx.w, bx.h);
    cairo_set_source_rgb(cr, 1, 0, 0); // bright red!
    cairo_set_line_width(cr, LST);
    cairo_stroke_preserve(cr);

    cairo_rectangle(cr, r2->x, r2->y, r2->w, r2->h);
    // cairo_set_source_rgb(cr, 1, 0, 0); // bright red!
    cairo_set_line_width(cr, LST);
    cairo_stroke(cr);

    // connect the two rects by their nearest points, so the line doesn't cross either of them.
    if(clear) {
        double x0, y0, x1, y1;
        joinaxis(r2->x, r2->w, bx.x, bx.w, &x0, &x1);
        joinaxis(r2->y, r2->h, bx.y, bx.h, &y0, &y1);
        printf("connecting line: %2.2f,%2.2f to %2.2f,%2.2f\n", x0, y0, x1, y1);
        cairo_move_to(cr, x0, y0);
        cairo_line_to(cr, x1, y1);
        cairo_stroke(cr);
    }


    cairo_destroy (cr);

    cairo_status_t wst=cairo_surface_write_to_png(surf2, outname);
    if(wst != CAIRO_STATUS_SUCCESS) {
        fprintf(stderr, "Can't write %s: %s\n", outname, cairo_status_to_string(wst));
        exit(EXIT_FAILURE);
    }
    cairo_surface_destroy (surf0);
    cairo_surface_destroy (surf2);
    free(ijpg);
    free(iconft);

    return 0;
}
