// expect: ill-formed: line 4: the function main shall not be named by an expression ([basic.start.main]/3)
// [basic.start.main]/3 (S92): `&main` names main. Clang 21 and GCC 16 accept it (with -pedantic-errors they reject it:
// "referring to 'main' within an expression is a Clang extension", "ISO C++ forbids taking address of function '::main'")
int main() { int (*p)() = &main; return p == nullptr; }
