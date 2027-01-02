// [dcl.link]/5 (S92): a pointer to function declared in the body of a function defined in a linkage-specification of C
// language linkage, and the type-id of a cast there: do their function types have C language linkage?
// clang++ -std=c++2c -pedantic-errors dcl-link-5-function-body-declarators.1.cpp && ./a.out; echo $?; g++ the same.
// Observed: both accept and exit 0 (neither gives function types a language linkage; catalogue function-type-language-linkage).
// kijun: ill-formed (the local `q` is a pointer to a C function, `g` a C++ function: [dcl.link]/1).
int g(int x) { return x; }
extern "C" int f() { int (*q)(int) = g; return q(0); }
int main() { return f(); }
