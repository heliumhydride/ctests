#include <stdio.h>    // printf(), putchar(), fputs()
#include <stddef.h>   // size_t
#include <stdint.h>   // intmax_t
#include <stdbool.h>  // bool, true, false
#include "../include/architecture.h"  // enum opcodes

#define UTIL_USE_PP   // print_error(), print_info()
#define UTIL_USE_FILE // read_file()
#define UTIL_USE_ARGS // shift_args()
#include "../include/util.h"   // ..., string_t

#define STACK_SIZE 256

typedef struct {
    intmax_t stack[STACK_SIZE];
    size_t   sp;
    size_t   pc;
    bool     executing;
} Machine;

Machine create_default_machine(void)
{
    return (Machine){
        .stack = {0},
        .sp = 0,
        .pc = 0,
        .executing = true,
    };
}

void machine_trace(Machine m)
{
    print_info("Stack trace: {");
    print_info("    PC = 0x%08zx (%zd)", m.pc, m.pc);
    print_info("    SP = 0x%08zx (%zd)", m.sp, m.sp);
    print_info("    sizeof(stack) = %d", STACK_SIZE);
    print_info("    executing = %s", m.executing ? "true" : "false");
    print_info("}");
}

void print_usage(const char *program)
{
    fprintf(stderr, "usage: %s program.bin\n", program);
}

// later we will load raw binary from file (args)
int main(int argc, char* argv[])
{
    /*
    intmax_t program[] = {
        PUSH, '\0', PUSH, '\n', PUSH, '!', PUSH, 'd', PUSH, 'l',
        PUSH, 'r',  PUSH, 'o',  PUSH, 'W', PUSH, ' ', PUSH, ',',
        PUSH, 'o',  PUSH, 'l',  PUSH, 'l', PUSH, 'e', PUSH, 'H',
        PUTS,
        HALT,
    };
    */
    const char *selfname = *argv;
    shift_args(&argc, &argv);
    if(argc <= 0) {
        print_error("%s: Invalid usage", selfname);
        print_usage(selfname);
        return 1;
    }
    string_t program_raw = read_file(*argv);
    if(program_raw.data == NULL) {
        print_error("%s: Failed to read file '%s'. Bailing out.", selfname, *argv);
        return 1;
    }
    intmax_t *program = (intmax_t*)(program_raw.data);

    Machine m = create_default_machine();
    print_info("Initialized virtual machine, starting with:");
    machine_trace(m);

    while(m.executing && m.pc < sizeof(program)) {
        intmax_t op = program[m.pc++];
        switch(op) {
            case OP_PUSH:
                m.stack[m.sp++] = program[m.pc++];
                break;
            case OP_POP:
                --m.sp;
                break;
            case OP_ADD: {
                intmax_t a = m.stack[--m.sp];
                intmax_t b = m.stack[--m.sp];
                m.stack[++m.sp] = a+b;
            }   break;
            case OP_SUB: {
                intmax_t a = m.stack[--m.sp];
                intmax_t b = m.stack[--m.sp];
                m.stack[++m.sp] = a-b;
            }   break;
            case OP_PRINT:
                printf("%zd\n", m.stack[m.sp-1]);
                break;
            case OP_PUTC:
                putchar((char)(m.stack[m.sp-1]));
                break;
            case OP_PUTS: {
                char c;
                while((c = (char)(m.stack[--m.sp])))
                    putchar(c);
            }   break;
            case OP_HALT:
                print_info("System halted, halt instruction at 0x%x.", m.pc);
                m.executing = false;
                break;
            case OP_DEBUG:
                print_info("DEBUG instruction encountered, tracing stack");
                machine_trace(m);
                break;
            default:
                print_error("ILLEGAL opcode '0x%x'. Bailing out. But I can trace the stack for you:", op);
                machine_trace(m);
                print_error("^^^^^^^^^^^^^^^^");
                return 1;
        }
    }
    print_info("EXECUTION FINISHED: READ %zu instructions (%zu bytes).", m.pc, m.pc * sizeof(m.stack[0]));
    return 0;
}
