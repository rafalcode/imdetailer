/* imdwiki: giant red wikiHow style arrows. See wikihow0.png for the inspiration.
 * The image is reduced to fit the canvas, and each point in the conft file gets
 * a ridiculously big mouse pointer with its tip on it. */
#include<math.h>
#include<stdlib.h>
#include<stdio.h>
#include<string.h>
#include<cairo/cairo.h>
#include<cairo_jpg.h>

#define WPDF 842.
#define HPDF 595.
#define ARFRAC 0.55 // arrow height as fraction of the smallest side of the output. This is where the joke is.
#define ARW 200. // the arrow is drawn on a 200x305 grid, tip at 0,0
#define ARH 305.
#define ARLW 8. // its outline, on the same grid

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

/* the arrow's outline, tip at 0,0 and body going down and right */
void arrowpath(cairo_t *cr)
{
    cairo_new_path(cr);
    cairo_move_to(cr, 0, 0);
    cairo_line_to(cr, 0, 258); // left side down
    cairo_line_to(cr, 63, 194); // in to the tail
    cairo_line_to(cr, 95, 273);
    cairo_curve_to(cr, 107, 303, 153, 294, 141, 264); // rounded end of the tail
    cairo_line_to(cr, 105, 176); // back up
    cairo_line_to(cr, 193, 173); // right corner
    cairo_close_path(cr);
}

/* giant arrow with its tip at x,y on a cw x ch canvas. If there's more room to the left and/or above, it gets mirrored. */
void drawarrow(cairo_t *cr, double x, double y, double cw, double ch)
{
    double sc=ARFRAC*fmin(cw, ch)/ARH;
    int fx=1, fy=1;
    if((x+ARW*sc>cw) && (x>cw-x))
        fx=-1;
    if((y+ARH*sc>ch) && (y>ch-y))
        fy=-1;
    // still too big? Shrink until it fits. We are on the roomier side, so it stays pretty big.
    sc=fmin(sc, (fx>0 ? cw-x : x)/ARW);
    sc=fmin(sc, (fy>0 ? ch-y : y)/ARH);
    printf("arrow: tip=%2.2f,%2.2f flipx=%i flipy=%i height=%2.2f\n", x, y, fx<0, fy<0, sc*ARH);

    cairo_save(cr);
    cairo_translate(cr, x, y);
    cairo_scale(cr, fx*sc, fy*sc);
    arrowpath(cr);
    cairo_set_source_rgb(cr, .87, .2, .25); // wikiHow red
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(cr, 0, 0, 0);
    cairo_set_line_width(cr, ARLW);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    cairo_stroke(cr);
    cairo_restore(cr);
}

void prtusage(char *progname)
{
    printf("this is %s, it puts giant red wikiHow style arrows on a reduced version of the image.\n", progname);
    printf("It requires one argument. A root file name, for which a \".jpg\" and \".conft\" need to be available.\n");
    printf("The conft file has x and y on separate lines, and each point gets an arrow.\n");
}

int main (int argc, char *argv[])
{
    if(argc!=2) {
        prtusage(argv[0]);
        exit(EXIT_FAILURE);
    }

    size_t namesz=strlen(argv[1])+16;
    char *ijpg=calloc(namesz, sizeof(char));
    sprintf(ijpg, "%s.jpg", argv[1]);
    char *iconft=calloc(namesz, sizeof(char));
    sprintf(iconft, "%s.conft", argv[1]);
    char *outname=calloc(namesz, sizeof(char));
    sprintf(outname, "%s_wiki.png", argv[1]);

    int i;
    larr_t *la=slurplines(iconft);
    if((la->asz<2) || (la->asz%2)) {
        fprintf(stderr, "%s has %i lines, it needs two (x and y) for each point\n", iconft, la->asz);
        exit(EXIT_FAILURE);
    }

    cairo_surface_t *surf0 = cairo_image_surface_create_from_jpeg(ijpg);
    if(cairo_surface_status(surf0) != CAIRO_STATUS_SUCCESS) {
        fprintf(stderr, "Can't read %s as a JPEG: %s\n", ijpg, cairo_status_to_string(cairo_surface_status(surf0)));
        exit(EXIT_FAILURE);
    }
    int iw = cairo_image_surface_get_width (surf0);
    int ih = cairo_image_surface_get_height (surf0);

    double fac=fmin(WPDF/iw, HPDF/ih);
    int cw=fmax(1, round(iw*fac)), ch=fmax(1, round(ih*fac));
    printf("input image w=%i,h=%i, output w=%i,h=%i\n", iw, ih, cw, ch);

    cairo_surface_t *surf2 = cairo_image_surface_create(CAIRO_FORMAT_RGB24, cw, ch);
    cairo_t *cr = cairo_create(surf2);
    cairo_save(cr);
    cairo_scale(cr, (double)cw/iw, (double)ch/ih);
    cairo_set_source_surface (cr, surf0, 0, 0);
    cairo_pattern_set_extend(cairo_get_source(cr), CAIRO_EXTEND_PAD); // no dark fringe on the edges
    cairo_paint(cr);
    cairo_restore(cr);

    for(i=0;i<la->asz;i+=2) {
        // points outside of the image are brought back to its edge
        double x=fmin(fmax(atof(la->l[i]), 0), iw)*cw/iw;
        double y=fmin(fmax(atof(la->l[i+1]), 0), ih)*ch/ih;
        drawarrow(cr, x, y, cw, ch);
    }
    cairo_destroy (cr);

    cairo_status_t wst=cairo_surface_write_to_png(surf2, outname);
    if(wst != CAIRO_STATUS_SUCCESS) {
        fprintf(stderr, "Can't write %s: %s\n", outname, cairo_status_to_string(wst));
        exit(EXIT_FAILURE);
    }

    cairo_surface_destroy (surf0);
    cairo_surface_destroy (surf2);
    for(i=0;i<la->asz;++i)
        free(la->l[i]);
    free(la->l);
    free(la->lz);
    free(la);
    free(ijpg);
    free(iconft);
    free(outname);

    return 0;
}
