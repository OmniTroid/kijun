// expect: ill-formed: line 6: cannot convert int(*)(int) to int(*)(int) extern "C"
// [dcl.link]/1, /5, [dcl.typedef]/1 (S93): a typedef-name of a function type declared in a linkage-specification names a
// function type with C language linkage, whose pointer a C++ function's address does not convert to. Clang 21 and GCC 16
// accept it.
extern "C" { typedef int CF(int); }
int g(int x) { return x; } CF* x = g;
int main() { return x(0); }
