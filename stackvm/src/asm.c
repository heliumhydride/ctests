#include <stdio.h>  // printf(), fopen(), fputc(), fclose(), fread()
#include <stdint.h> // intmax_t
#include <string.h> // strcmp(), strlen()
#include <ctype.h>  // isspace(), isdigit(), isprint()
#include "../include/architecture.h" // enum opcodes

#define UTIL_USE_PP     // print_error(), print_info()
#define UTIL_USE_ARGS   // shift_args()
#define UTIL_USE_DA     // da_append(), da_destroy()
#define UTIL_USE_FILE   // read_file()
#include "../include/util.h" // ..., string_t

typedef struct {
    char   *data;
    size_t count;
    size_t capacity;
} string_builder_t;

typedef struct {
    intmax_t *data;
    size_t   count;
    size_t   capacity;
} program_t;

typedef struct {
    char   *input;
    size_t line;        // for diagnostics
    size_t line_offset; // for diagnostics
    size_t offset;
    size_t max_offset;
} lexer_t;

typedef struct {
    enum {
        TOKEN_KEYWORD, // halt
        TOKEN_INTLIT,  // 69
        TOKEN_CHAR,    // 'c'
        TOKEN_STRING,  // "Hello"
        TOKEN_EOF,     // [end of file]
        TOKEN_INVALID  // [invalid token]
    } type;
    union {
        opcode_t opcode;
        intmax_t integer_value;
        char     character;
        string_t string;
    };
} token_t;

int isintlit(const char *s)
{
    if(s == NULL || *s == '\0') return 0;
    int i = 0;
    while(isdigit(s[i]))  i++;
    return s[i] == '\0';
}

void print_nth_line(char *s, size_t line, FILE* fp)
{
    char *p = s;
    size_t skipped = 0;
    while(*p++) {
        if(*p == '\n')  ++skipped;
        if(skipped == (line-1)) break;
    }
    while(*p++ && *p != '\n')
        fputc(*p, fp);
    fputc('\n', fp);
}

int ischarlit(const char *s)
{
    // TODO hex and octal char literals e.g. \033, \x1b
    if(s == NULL || *s == '\0') return 0;
    size_t len = strlen(s);
    if(s[0] != '\'' || s[len-1] != '\'') return 0;
    if(len == 3) return isprint(s[1]);
    if(len != 4) return 0;

    if(s[1] != '\\') return 0;
    switch(s[2]) {
        case '0':
        case 'a':
        case 'n':
        case 't':
        case 'r':
        case '\\':
        case '\'':
        case '"':
        case 'v':
            return 1;
    }
    return 0;
}

token_t next_token(lexer_t *lexer)
{
    token_t t = {
        .type = TOKEN_INVALID,
        {0}
    };

    string_builder_t word = {0};
    char c = lexer->input[lexer->offset];
    while(!isspace(c) && lexer->offset < lexer->max_offset) {
        da_append(&word, c);
        c = lexer->input[++lexer->offset];
    }
    da_append(&word, '\0');

    if(c == '\n') {
        ++lexer->line;
        lexer->line_offset = 0;
    }

    while(isspace(c))
        c = lexer->input[++lexer->offset];

    if(isintlit(word.data)) {
        t.type          = TOKEN_INTLIT;
        t.integer_value = atol(word.data); // TODO use generic to dispatch to atoi, atol, atoll
    } else if(ischarlit(word.data)) {
        t.type      = TOKEN_CHAR;
        t.character = 'x'; // TODO extract character from literal
    } else if(!strcmp(word.data, "halt")) {
        t.type   = TOKEN_KEYWORD;
        t.opcode = OP_HALT;
    } else if(!strcmp(word.data, "push")) {
        t.type   = TOKEN_KEYWORD;
        t.opcode = OP_PUSH;
    } else if(!strcmp(word.data, "pop")) {
        t.type   = TOKEN_KEYWORD;
        t.opcode = OP_POP;
    } else if(!strcmp(word.data, "add")) {
        t.type   = TOKEN_KEYWORD;
        t.opcode = OP_ADD;
    } else if(!strcmp(word.data, "sub")) {
        t.type   = TOKEN_KEYWORD;
        t.opcode = OP_SUB;
    } else if(!strcmp(word.data, "putc")) {
        t.type   = TOKEN_KEYWORD;
        t.opcode = OP_PUTC;
    } else if(!strcmp(word.data, "puts")) {
        t.type   = TOKEN_KEYWORD;
        t.opcode = OP_PUTS;
    } else if(!strcmp(word.data, "print")) {
        t.type   = TOKEN_KEYWORD;
        t.opcode = OP_PRINT;
    } else if(!strcmp(word.data, "debug")) {
        t.type   = TOKEN_KEYWORD;
        t.opcode = OP_DEBUG;
    } else if(lexer->offset >= lexer->max_offset-1) {
        t.type = TOKEN_EOF;
    }

    da_destroy(&word);
    return t;
}

void print_usage(const char *program)
{
    fprintf(stderr, "usage: %s src.s [dest.bin]\n", program);
}

void lexer_diagnostic(lexer_t lexer)
{
    fprintf(stderr, "            %3d | ", (int)lexer.line);
    print_nth_line(lexer.input, lexer.line, stderr);
    fprintf(stderr, "                  %*s\n", (int)lexer.line_offset, "^");
}

int main(int argc, char *argv[])
{
    const char *program = *argv;
    shift_args(&argc, &argv);

    if(argc <= 0) {
        print_error("invalid usage.");
        print_usage(program);
        return 1;
    }

    const char *src_filename  = argv[0];
    char *dest_filename = "out.bin";
    if(argc >= 2)  dest_filename = argv[1];
    shift_args(&argc, &argv);

    string_t source_code = read_file(src_filename);
    if(source_code.data == NULL) {
        print_error("%s: Failed to read file '%s'. Bailing out.", program, src_filename);
        return 1;
    }

    program_t out = {0};

    /* TODOS
        TODO parse the tokens, e.g. 'add', '"String"', 10, ...
        TODO for strings, reverse them and output corresponding
             push instruction for each character
    */

    lexer_t lexer = {
        .input       = source_code.data,
        .offset      = 0,
        .max_offset  = source_code.count,
        .line        = 1,
        .line_offset = 0
    };
    token_t t = next_token(&lexer);
    while(t.type != TOKEN_EOF) {
        switch(t.type) {
            case TOKEN_INTLIT:
                da_append(&out, t.integer_value);
                break;
            case TOKEN_CHAR:
                da_append(&out, t.character);
                break;
            case TOKEN_KEYWORD:
                da_append(&out, t.opcode);
                break;
            case TOKEN_INVALID:
                print_error("%s:%zu:%zu: invalid token", src_filename, lexer.line, lexer.line_offset);
                lexer_diagnostic(lexer);
                return 1;
            default: // TODO doesn't print previous token
                print_error("%s:%zu:%zu: unhandeled previous token", src_filename, lexer.line, lexer.line_offset);
                lexer_diagnostic(lexer);
                return 1;
        }
        t = next_token(&lexer);
    }

    FILE *dest_fp = fopen(dest_filename, "wb");
    if(dest_fp == NULL) {
        print_error("%s: Openning file '%s' for writing failed. Bailing out.", program, dest_filename);
        return 1;
    }

    fwrite(out.data, sizeof(*out.data), out.count, dest_fp);
    fclose(dest_fp);
    da_destroy(&out);
    return 0;
}
