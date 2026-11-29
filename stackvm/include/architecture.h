#ifndef ARCH_H
#define ARCH_H

typedef enum opcodes {
    OP_PUSH,
    OP_POP,
    OP_ADD,
    OP_SUB,
    OP_PRINT,
    OP_PUTC,
    OP_PUTS,
    OP_HALT,
    OP_DEBUG
} opcode_t;
// TODO JUMP, JE (conditional jump)

#endif // ARCH_H
