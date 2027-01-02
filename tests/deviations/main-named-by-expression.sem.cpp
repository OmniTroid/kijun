// expect: ill-formed: line 6: the function main shall not be named by an expression ([basic.start.main]/3)
// [basic.start.main]/3: a call of main names it; accepted before S92 (a bug since the first commit). Clang 21 and GCC 16
// accept it (with -pedantic-errors they reject it: "referring to 'main' within an expression is a Clang extension", "ISO C++
// forbids taking address of function '::main'")
int main();
int f() { return main(); }
int main() { return 0; }
