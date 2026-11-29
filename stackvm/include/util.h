#ifndef UTIL_H
#define UTIL_H

#include <stdarg.h> // va_list, va_start(), va_end()

#define ANSI_RED  "\033[1;31m"
#define ANSI_BLUE "\033[1;34m"
#define ANSI_NORM "\033[0m"

typedef struct {
    char   *data;
    size_t count;
} string_t;

#define STRING_FMT    "%*s"
#define STRING_ARG(s) (int)s.count, s.data

void print_error(const char* format, ...);
void print_info(const char* format, ...);
void shift_args(int *argcp, char ***argvp);
string_t read_file(const char *path);

/*
    Dynamic arrays
*/
#ifdef UTIL_USE_DA
#include <stdlib.h> // malloc()

#define da_reserve_memory(da, size)                                                 \
    do {                                                                            \
        if((size) > (da)->capacity) {                                               \
            if((da)->capacity == 0) (da)->capacity = 1;                             \
            while((size) > (da)->capacity)  (da)->capacity *= 2;                    \
            (da)->data = realloc((da)->data, (da)->capacity * sizeof(*(da)->data)); \
            if((da)->data == NULL) print_error("memory error");                     \
        }                                                                           \
    } while(0)

#define da_append(da, x)                                \
    do {                                                \
        da_reserve_memory((da), (da)->count+1);         \
        (da)->data[(da)->count++] = (x);                \
    } while(0)

// #define da_pop(da)  if((da)->count > 0) (da)->count--

#define da_destroy(da)       \
    do {                     \
        free((da)->data);    \
        (da)->count = 0;     \
        (da)->capacity = 0;  \
        (da)->data = NULL;   \
    } while(0)

#endif // UTIL_USE_DA

/*
    Pretty print
*/
#ifdef UTIL_USE_PP
#include <stdio.h>  // fprintf(), vfprintf(), fputc()
void print_error(const char* format, ...)
{
    va_list args;
    fprintf(stderr, "[" ANSI_RED " ERROR" ANSI_NORM "]:: ");
    va_start(args,format);
    vfprintf(stderr, format, args);
    va_end(args);
    fputc('\n', stderr);
}

void print_info(const char* format, ...)
{
    va_list args;
    fprintf(stderr, "[" ANSI_BLUE "  INFO" ANSI_NORM "]:: ");
    va_start(args,format);
    vfprintf(stderr, format, args);
    va_end(args);
    fputc('\n', stderr);
}
#endif // UTIL_USE_PP

/*
    Argument utilities
*/
#ifdef UTIL_USE_ARGS
void shift_args(int *argcp, char ***argvp)
{
    (void)(*argcp)--;
    (void)(*argvp)++;
}
#endif // UTIL_USE_ARGS

/*
    File utilities
*/
#ifdef UTIL_USE_FILE
#include <stdio.h>  // fopen(), ftell(), fclose(), fread()
#include <stdlib.h> // malloc()
string_t read_file(const char *path)
{
    string_t s = {0};
    FILE *fileptr = fopen(path, "rb");
    if(fileptr == NULL) return s;

    fseek(fileptr, 0L, SEEK_END);
    size_t filesize = ftell(fileptr);
    fseek(fileptr, 0L, SEEK_SET);

    s.count = filesize;
    s.data   = malloc(filesize * sizeof(*s.data));
    if(s.data == NULL) {
        s.count = 0;
        return s;
    }

    fread(s.data, sizeof(*s.data), s.count, fileptr);
    fclose(fileptr);
    return s;
}
#endif // UTIL_USE_FILE
#endif // UTIL_H
