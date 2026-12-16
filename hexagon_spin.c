
/*
    Spinning RGB hexagon in the terminal

    COMPILATION
        cc hexagon_spin.c -O2 -Wall -Wextra -Wpedantic -Werror

    NOTE
        Your terminal needs to support:
            ANSI escape sequences
            Truecolor

    REFERENCES
        Inspired from "Terminal is All You Need" from Tsoding
            https://www.youtube.com/watch?v=hKXsGZGeOic

    made with ♡ by heliumhydride
*/


#define _XOPEN_SOURCE 500 // usleep()
#include <unistd.h>       // usleep()
#include <stdio.h>        // printf(), putchar()
#include <stdbool.h>      // bool, true, false
#include <math.h>         // M_PI, cosf(), sinf(), fmodf(), fabsf()

#define SIZE 70
#define TOLERANCE 8.0f

typedef struct {
    int r,g,b;
} color_t;

typedef struct {
    float h,s,v;
} hsv_t;

typedef struct {
    float x,y;
} vec2f_t;
typedef vec2f_t point_t;

typedef struct {
    point_t a,b,c,d,e,f;
} hexagon_t;

color_t hsv2rgb(hsv_t col)
{
    // normaliser l'angle
    col.h = fmodf(col.h, 2*M_PI);

    const float h = col.h / (M_PI/3);
    const float C = col.v * col.s;
    const float X = C * (1 - fabsf(fmodf(h,2)-1));
    const float m = col.v - C;

    float r = 0, g = 0, b = 0;
    if(0 <= h && h < 1) {
        r = C;  g = X;  b = 0;
    } else if(1 <= h && h < 2) {
        r = X;  g = C;  b = 0;
    } else if(2 <= h && h < 3) {
        r = 0;  g = C;  b = X;
    } else if(3 <= h && h < 4) {
        r = 0;  g = X;  b = C;
    } else if(4 <= h && h < 5) {
        r = X;  g = 0;  b = C;
    } else if(5 <= h && h < 6) {
        r = C;  g = 0;  b = X;
    }

    r += m; r *= 255.0f;
    g += m; g *= 255.0f;
    b += m; b *= 255.0f;
    return (color_t){(int)r, (int)g, (int)b};
}

/* supposed to be near_zero, but in practice
   just some kind of tolerance function       */
bool near_zero(const float x)
{
    return (-TOLERANCE <= x && x <= TOLERANCE);
}

bool is_on_hexagon(const point_t p, const hexagon_t h)
{
    const float c1 = (h.b.x - h.a.x)*(p.y - h.a.y) -
                     (h.b.y - h.a.y)*(p.x - h.a.x);
    const float c2 = (h.c.x - h.b.x)*(p.y - h.b.y) -
                     (h.c.y - h.b.y)*(p.x - h.b.x);
    const float c3 = (h.d.x - h.c.x)*(p.y - h.c.y) -
                     (h.d.y - h.c.y)*(p.x - h.c.x);
    const float c4 = (h.e.x - h.d.x)*(p.y - h.d.y) -
                     (h.e.y - h.d.y)*(p.x - h.d.x);
    const float c5 = (h.f.x - h.e.x)*(p.y - h.e.y) -
                     (h.f.y - h.e.y)*(p.x - h.e.x);
    const float c6 = (h.a.x - h.f.x)*(p.y - h.f.y) -
                     (h.a.y - h.f.y)*(p.x - h.f.x);

    if(near_zero(c1) && ((p.x - h.a.x)*((p.x - h.b.x)) + (p.y - h.a.y)*((p.y - h.b.y))) <= 0) return true;
    if(near_zero(c2) && ((p.x - h.b.x)*((p.x - h.c.x)) + (p.y - h.b.y)*((p.y - h.c.y))) <= 0) return true;
    if(near_zero(c3) && ((p.x - h.c.x)*((p.x - h.d.x)) + (p.y - h.c.y)*((p.y - h.d.y))) <= 0) return true;
    if(near_zero(c4) && ((p.x - h.d.x)*((p.x - h.e.x)) + (p.y - h.d.y)*((p.y - h.e.y))) <= 0) return true;
    if(near_zero(c5) && ((p.x - h.e.x)*((p.x - h.f.x)) + (p.y - h.e.y)*((p.y - h.f.y))) <= 0) return true;
    if(near_zero(c6) && ((p.x - h.f.x)*((p.x - h.a.x)) + (p.y - h.f.y)*((p.y - h.a.y))) <= 0) return true;

    return false;
}

void display_color(const color_t col)
{
    printf("\033[48;2;%d;%d;%dm ", col.r, col.g, col.b);
}

// lambda c'est commun pr une constante devant un vecteur
void scale_hexagon(hexagon_t *hp, const float lambda)
{
    hp->a.x *= lambda;
    hp->a.y *= lambda;
    hp->b.x *= lambda;
    hp->b.y *= lambda;
    hp->c.x *= lambda;
    hp->c.y *= lambda;
    hp->d.x *= lambda;
    hp->d.y *= lambda;
    hp->e.x *= lambda;
    hp->e.y *= lambda;
    hp->f.x *= lambda;
    hp->f.y *= lambda;
}

void shift_hexagon(hexagon_t *hp, const vec2f_t v)
{
    hp->a.x += v.x;
    hp->b.x += v.x;
    hp->c.x += v.x;
    hp->d.x += v.x;
    hp->e.x += v.x;
    hp->f.x += v.x;

    hp->a.y += v.y;
    hp->b.y += v.y;
    hp->c.y += v.y;
    hp->d.y += v.y;
    hp->e.y += v.y;
    hp->f.y += v.y;
}

int main(void)
{
    const size_t width  = SIZE;
    const size_t height = SIZE/2;

    float angle = 0.0f;
    while(1) {
        const float step = 2*M_PI/6;
        const hsv_t hexagon_hsv = {angle, 0.6f, 1.0f};
        hexagon_t h = {
            {cosf(0*step + angle), sinf(0*step + angle)},
            {cosf(1*step + angle), sinf(1*step + angle)},
            {cosf(2*step + angle), sinf(2*step + angle)},
            {cosf(3*step + angle), sinf(3*step + angle)},
            {cosf(4*step + angle), sinf(4*step + angle)},
            {cosf(5*step + angle), sinf(5*step + angle)},
        };

        /* notre hexagone tient sur un cercle trigonométrique,
           mais on veut qui tienne sur presque tout l'écran   */
        scale_hexagon(&h, width/4);
        //                ^^^^^ le diametre horizontal de l'hexagone

        // il faut le centrer sur le cadre aussi
        const vec2f_t v = {width/2 - 1, height/2 - 1};
        shift_hexagon(&h, v);

        for(size_t y = 0; y < height; ++y) {
            for(size_t x = 0; x < width; ++x) {
                const point_t p = {x,y};
                const color_t col = hsv2rgb(hexagon_hsv);
                if(is_on_hexagon(p, h)) display_color(col);
                else                    printf(" ");
                printf("\033[0m");
            }
            putchar('\n');
        }
        printf("\033[%zuD", width);
        printf("\033[%zuA", height);
        angle += M_PI/96;
        usleep(8333);
    }
    return 0;
}
