/*
    Todo list TUI in C, without (n)curses

    COMPILE
        Built with
            cc todo_tui.c -Wall -Wextra -Wpedantic -Werror -std=c99

    KEYBINDS
        n/a                 append new task after cursor
        i                   insert new task before cursor
        d/delete/backspace  delete item
        space/enter         (un)check task
        T                   insert new section
        t                   append new section
        +/-                 move item up/down
        s                   save
        q                   quit
        m                   modify item label
        A                   delete finished tasks
        o                   move all finished tasks to the bottom of the list (order by state)

    made with ♡ by heliumhydride

    TODOS
        TODO BUG dyn array corruption when deleting all and inserting/appending anything after
             but this doesn't happen with autodelete

        TODO hide cursor on terminal, show on input
        TODO int parse_todo_file(const char *path), use errno
        TODO int write_todo_file(const char *path)
        TODO [4] specify a TODOFILE file as argument
                format:
                    // vv arbitrary num of spaces
                    --     section title
                    [x]    Done
                    [ ]    Do this please
                    // comment
                like make, default looks for 'TODO' but another can be specified from the args
        TODO save file (s)
        TODO ask to save when closing if not already saved (catch ctrl+c better) ?
        TODO formatting: if we have todo separators/titles, the end of the section must have an additional newline
        TODO --help
            usage: todo [todofile]
        TODO factor into separate codebase and source files
        TODO [3] windows win32 api specific compatibility
*/

#define _XOPEN_SOURCE 500 // strdup()
#include <stdio.h>        // printf(), putchar(), fflush(), puts(), fgets()
#include <stdbool.h>      // bool, true, false
#include <string.h>       // strdup(), strcpy(), strlen()
#include <unistd.h>       // read()
#include <stdlib.h>       // realloc(), free(), qsort()
#include <errno.h>        // perror()

#ifdef _WIN32
#include <windows.h>   /* GetStdHandle(), GetConsoleScreenBufferInfo(),
                          SetConsoleCtrlHandler(), ...
                       */
#else // On Unix
#include <sys/ioctl.h> // struct winsize, ioctl()
#include <signal.h>    // signal()
#include <termios.h>   // tcgetattr(), tcsetattr(), struct termios
#endif // _WIN32


#define HEADER_TITLE  "TODO LIST"
#define PADDING_TOP   3
#define PADDING_LEFT  5
#define CHECKBOX_DONE ANSI_GREEN"X"ANSI_NORM
#define CHECKBOX_TBD  ANSI_RED"_"ANSI_NORM
#define INPUT_BUF_MAX 1024

/*
    Useful defines/macros
*/

#define ANSI_NORM    "\033[0m"
#define ANSI_BOLD    "\033[1m"
#define ANSI_UNDER   "\033[4m"
#define ANSI_SWAP    "\033[7m"
#define ANSI_RED     "\033[1;31m"
#define ANSI_GREEN   "\033[1;32m"
#define ANSI_YELLOW  "\033[1;33m"
#define ANSI_BLUE    "\033[1;34m"
#define ANSI_MAGENTA "\033[1;35m"
#define ANSI_CYAN    "\033[1;36m"

#ifdef NO_UTF8
    #define VERTICAL_BAR       "|"
    #define HORIZONTAL_BAR     "-"
    #define LOWER_LEFT_CORNER  "\\"
    #define LOWER_RIGHT_CORNER "/"
    #define UPPER_LEFT_CORNER  "/"
    #define UPPER_RIGHT_CORNER "\\"
#else
    #define VERTICAL_BAR       "\xe2\x94\x82"
    #define HORIZONTAL_BAR     "\xe2\x94\x80"
    #define LOWER_LEFT_CORNER  "\xe2\x94\x94"
    #define LOWER_RIGHT_CORNER "\xe2\x94\x98"
    #define UPPER_LEFT_CORNER  "\xe2\x94\x8c"
    #define UPPER_RIGHT_CORNER "\xe2\x94\x90"
#endif // NO_UTF8

/*
    Global variables
*/

static bool quit;
#ifndef _WIN32 // On Unix
static struct termios old_tio, new_tio;
#endif // !_WIN32

/*
    Typedefs
*/

typedef struct {
    enum {
        TODO_KIND_ITEM,
        TODO_KIND_TITLE
    } kind;
    char *string;
    bool done;    // TODO_KIND_ITEM
} todo_t;

typedef struct {
    todo_t  *data;
    size_t  count;
    size_t  capacity;
} todolist_t;

#ifdef _WIN32
struct winsize {
    unsigned short ws_row;
    unsigned short ws_col;
    unsigned short ws_xpixel;  /* unused */
    unsigned short ws_ypixel;  /* unused */
};
#endif // _WIN32

#define __TODO(msg)   do { fprintf(stderr, "%s: %d: \033[7;33mTODO\033[0m   %s\n", __FILE__, __LINE__, (msg)); abort(); } while(0)

#define da_reserve_memory(da, size)                                                 \
    do {                                                                            \
        if((size) > (da)->capacity) {                                               \
            if((da)->capacity == 0) (da)->capacity = 1;                             \
            while((size) > (da)->capacity)  (da)->capacity *= 2;                    \
            (da)->data = realloc((da)->data, (da)->capacity * sizeof(*(da)->data)); \
            if((da)->data == NULL) perror("realloc");                               \
        }                                                                           \
    } while(0)

#define da_append(da, x)                                \
    do {                                                \
        da_reserve_memory((da), (da)->count+1);         \
        (da)->data[(da)->count++] = (x);                \
    } while(0)

#define da_pop(da)  if((da)->count > 0) (da)->count--

/* Note: we are using '_i' instead of 'i' because
         otherwise it could interfere with loops
         using 'size_t i'                         */
#define da_insert(da, x, pos)                           \
    do {                                                \
        da_reserve_memory((da), (da)->count+1);         \
        for(size_t _i = (da)->count; _i > (pos); --_i)  \
            (da)->data[_i] = (da)->data[_i-1];          \
        (da)->data[(pos)] = (x);                        \
        (da)->count++;                                  \
    } while(0)

#define da_delete(da, pos)                                \
    do {                                                  \
        for(size_t _i = pos; _i < (da)->count - 1 ; ++_i) \
            (da)->data[_i] = (da)->data[_i+1];            \
        da_pop((da));                                     \
    } while(0)

#define da_destroy(da)       \
    do {                     \
        free((da)->data);    \
        (da)->count = 0;     \
        (da)->capacity = 0;  \
        (da)->data = NULL;   \
    } while(0)

/*
    Callbacks 
*/

void ctrl_c(int unused)
{
    (void)unused;
    quit = true;
}

/*
    UI related
*/

void clear_screen(void)
{
    // [3]
    (void)printf("\033[H\033[J");
}

void move_to(size_t line, size_t col)
{
    // [3]
    (void)printf("\033[%zu;%zuH", line, col);
}

void hide_input(void)
{
    tcgetattr(STDOUT_FILENO, &old_tio);
    new_tio = old_tio;
    new_tio.c_lflag &= ~(ICANON | ECHO);
    tcsetattr(STDOUT_FILENO, TCSANOW, &new_tio);
}

void show_input(void)
{
    tcsetattr(STDOUT_FILENO, TCSANOW, &old_tio);
}

struct winsize get_termsize(void)
{
    struct winsize ws = {0};
#ifdef _WIN32
    HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    GetConsoleScreenBufferInfo(hConsole, &csbi);
    ws = {
        csbi.srWindow.Bottom - csbi.srWindow.Top + 1,
        csbi.srWindow.Right - csbi.srWindow.Left + 1,
        0, 0
    };
#else // On Unix
    ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws);
#endif // _WIN32
    return ws;
}

void draw_ui_frame(struct winsize ws)
{
    printf(UPPER_LEFT_CORNER);
    for(unsigned short i = 0; i < ws.ws_col-2; ++i)
        printf(HORIZONTAL_BAR);
    printf(UPPER_RIGHT_CORNER"\n");

    for(unsigned short i = 0; i < ws.ws_row-2; ++i) {
        printf(VERTICAL_BAR);
        for(unsigned short j = 0; j < ws.ws_col-2; ++j) {
            putchar(' ');
        }
        printf(VERTICAL_BAR"\n");
    }

    printf(LOWER_LEFT_CORNER);
    for(unsigned short i = 0; i < ws.ws_col-2; ++i)
        printf(HORIZONTAL_BAR);
    printf(LOWER_RIGHT_CORNER);
    fflush(stdout);
}

/*
    Todolist / todo_t display and management
*/

void print_singular_todo(todo_t t, int is_current)
{
    switch(t.kind) {
        case TODO_KIND_TITLE:
            if(is_current) printf(ANSI_SWAP);
            printf(HORIZONTAL_BAR HORIZONTAL_BAR "  ");
            fputs(t.string, stdout);
            printf("  " HORIZONTAL_BAR HORIZONTAL_BAR);
            if(is_current) printf(ANSI_NORM);
            break;
        case TODO_KIND_ITEM:
            printf("[%s] ", t.done ? CHECKBOX_DONE : CHECKBOX_TBD);
            if(is_current) printf(ANSI_SWAP);
            printf("%s", t.string);
            if(is_current) printf(ANSI_NORM);
            break;
    }
    fflush(stdout);
}

void print_todos(todolist_t todos, size_t select_line)
{
    for(size_t i = 0; i < todos.count; ++i) {
        move_to(PADDING_TOP + i+2, PADDING_LEFT);
        print_singular_todo(todos.data[i], i == select_line);
    }
}

void toggle_item(todolist_t *todos, size_t i)
{
    todos->data[i].done = !(todos->data[i].done);
}

void ask_todo_string(char *buf, size_t bufsize, size_t select_line)
{
    show_input();
    move_to(PADDING_TOP + 2+select_line, PADDING_LEFT+4);
    printf("\033[K");
    fgets(buf, bufsize, stdin);
    hide_input();
    size_t len = strlen(buf);
    buf[len-1] = '\0';
    if(len <= 1) strcpy(buf, " ");
}

void delete_todo_item(todolist_t *todos, size_t *select_line)
{
    free(todos->data[*select_line].string);
    da_delete(todos, *select_line);
    if(todos->count == *select_line)
        --(*select_line);
}

int cmp_done_state(const void *a, const void *b)
{
    return ((todo_t*)a)->done > ((todo_t*)b)->done;
}

/*
    Main program starts here
*/

//int main(int argc, char* argv[])
int main(void)
{
    // [3]
    quit = false;
    signal(SIGINT, ctrl_c);
    signal(SIGTERM, ctrl_c);

    struct winsize ws = get_termsize();

    size_t select_line = 0;
    todolist_t todos = {0};

    // [4]
    /*
    todo_t title = {TODO_KIND_TITLE, strdup("Section I"), false};
    todo_t t1 = {TODO_KIND_ITEM, strdup("Do this please"), false};
    todo_t t2 = {TODO_KIND_ITEM, strdup("This task is done"), true};
    da_append(&todos, title);
    da_append(&todos, t1);
    da_append(&todos, t2);
    */

    hide_input();
    clear_screen();
    while(!quit) {
        draw_ui_frame(ws);
        move_to(PADDING_TOP, PADDING_LEFT);
        printf(ANSI_BOLD ANSI_UNDER HEADER_TITLE ANSI_NORM);
        print_todos(todos, select_line);

        char buf[14];
        (void)read(STDIN_FILENO, buf, sizeof(buf));

        switch(buf[0]) {
            case '\033':  // Escape sequence
                if(buf[1] == '[') {
                    switch(buf[2]) {
                        case 'A': // Up arrow key
                            if(select_line > 0) --select_line;
                            break;
                        case 'B': // Down arrow key
                            if(select_line < todos.count-1) ++select_line;
                            break;
                        case '3': // Delete ?
                            if(buf[3] == '~') // Delete (could only put delete here because duplicate case statement)
                                delete_todo_item(&todos, &select_line);
                            break;
                    }
                }
                break;
            case ' ':
            case '\n': // Return
                if(todos.count > 0)
                    toggle_item(&todos, select_line);
                break;
            case 'd':
            case '\x7f': // Backspace
                delete_todo_item(&todos, &select_line);
                break;
            case 'm': {
                char buf[INPUT_BUF_MAX];
                ask_todo_string(buf, INPUT_BUF_MAX, select_line);
                free(todos.data[select_line].string);
                todos.data[select_line].string = strdup(buf);
            }   break;
            case 'a': // fallthrough
            case 'n':
                if(select_line < todos.count) ++select_line;
                // fallthrough
            case 'i': {
                char buf[INPUT_BUF_MAX];
                ask_todo_string(buf, INPUT_BUF_MAX, select_line);
                todo_t t = {
                    .done   = false,
                    .kind   = TODO_KIND_ITEM,
                    .string = strdup(buf),
                };
                da_insert(&todos, t, select_line);
            }   break;
            case 't':
                if(select_line < todos.count) ++select_line;
                // fallthrough
            case 'T': {
                char buf[INPUT_BUF_MAX];
                ask_todo_string(buf, INPUT_BUF_MAX, select_line);
                todo_t t = {
                    .done   = false,
                    .kind   = TODO_KIND_TITLE,
                    .string = strdup(buf),
                };
                da_insert(&todos, t, select_line);
            }   break;
            case '+': {
                if(select_line == 0) break;
                todo_t tmp = todos.data[select_line];
                todos.data[select_line] = todos.data[select_line-1];
                todos.data[select_line-1] = tmp;
                if(select_line > 0) --select_line;
                break;
            } break;
            case '-': {
                if(select_line >= todos.count-1) break;
                todo_t tmp = todos.data[select_line];
                todos.data[select_line] = todos.data[select_line+1];
                todos.data[select_line+1] = tmp;
                if(select_line < todos.count-1) ++select_line;
            }   break;
            case 'A': {
                select_line = 0; // easier than computing where to move
                for(size_t i = 0; i < todos.count; ++i) {
                    if(todos.data[i].done) {
                        free(todos.data[i].string);
                        da_delete(&todos, i);
                        --i;
                    }
                }
            }   break;
            case 'o':
                qsort(todos.data, todos.count, sizeof(todo_t), cmp_done_state);
                break;
            case 's':
                __TODO("TODOFILE saving (and loading first)");
                break;
            case 'q':
                quit = true;
                break;
        }
        clear_screen();
    }
    puts("ok, goodbye");
    show_input();
    for(size_t i = 0; i < todos.count; ++i)
        free(todos.data[i].string);
    da_destroy(&todos);
    return 0;
}
