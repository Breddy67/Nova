#pragma once
// Instruction set. Operands follow the opcode byte, little-endian:
//   u16 = constant or function index, u24 = jump target, u8 = small count/flag.
// The X-macro keeps the enum and the names used by --debug traces in sync.
#include <cstdint>

#define NOVA_OPCODES(X)                                                        \
    X(CONST)        /* u16 constant: push constants[i]                     */  \
    X(POP)          /* discard top of stack                                */  \
    X(DUP)          /* duplicate top of stack                              */  \
    X(ADD) X(SUB) X(MUL) X(DIV) X(MOD) X(POW) X(NEGATE) X(NOT)                 \
    X(EQ) X(NEQ) X(LT) X(GT) X(LTE) X(GTE)                                     \
    X(LOAD)         /* u16 name: push variable                             */  \
    X(STORE)        /* u16 name: assign top of stack, keep it              */  \
    X(DEFINE)       /* u16 name, u16 type: pop into a new variable         */  \
    X(JUMP)         /* u24 target                                          */  \
    X(JUMP_IF)      /* u24 target: pop, jump if truthy                     */  \
    X(JUMP_IF_NOT)  /* u24 target: pop, jump if falsy                      */  \
    X(CALL)         /* u16 function, u8 argc                               */  \
    X(RETURN)       /* pop return value, leave the frame, push it back     */  \
    X(BUILTIN)      /* u8 builtin id, u8 argc                              */  \
    X(INDEX)        /* object, index -> item                               */  \
    X(SLICE)        /* object, start, end, step -> slice                   */  \
    X(PRINT)        /* u8 argc, u8 isDebug; stack: args..., sep, end       */  \
    X(THROW)        /* pop value, unwind to the nearest catch              */  \
    X(TRY_START)    /* u24 catch address: install a handler                */  \
    X(TRY_END)      /* remove the innermost handler                        */  \
    X(HALT)

enum class OpCode : uint8_t {
#define X(name) name,
    NOVA_OPCODES(X)
#undef X
};

inline const char* opName(OpCode op) {
    static const char* names[] = {
#define X(name) #name,
        NOVA_OPCODES(X)
#undef X
    };
    return names[static_cast<int>(op)];
}
