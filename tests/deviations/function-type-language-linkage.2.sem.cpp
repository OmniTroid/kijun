// expect: ill-formed: line 6: cannot convert int(*)(int) to int(*)(int) extern "C"
// [dcl.link]/1, /5 (S92): a typedef-name declared in a linkage-specification names a pointer to a C function, which a C++
// function's address does not convert to. Clang 21 and GCC 16 accept it.
extern "C" { typedef int (*CF)(int); }
int g(int x) { return x; }
CF x = g;
int main() { return x(0); }
