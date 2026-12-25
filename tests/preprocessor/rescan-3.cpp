// [cpp.rescan]/3: self-reference and mutual recursion
#define foo foo + bar
#define bar foo * 2
foo;
bar;
#define AA BB
#define BB AA
AA BB
#define ident(x) x
#define self(x) self(x) ident(self)(x)
self(1)
#define EMPTY
#define DEFER(x) x EMPTY
#define EVAL(x) x
#define rec() 1 + DEFER(rec)()
rec()
EVAL(rec())
