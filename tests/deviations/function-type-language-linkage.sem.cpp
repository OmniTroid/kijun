// expect: ill-formed: line 6: cannot convert int(*)(int) extern "C" to int(*)(int)
// [dcl.link]/1 (S92): "Two function types with different language linkages are distinct types even if they are otherwise
// identical": the function-to-pointer conversion of a C function gives a pointer to a C function, which no pointer to a C++
// function holds. Clang 21 and GCC 16 accept it.
extern "C" int c(int x) { return x; }
int (*pc)(int) = c;
int main() { return pc(0); }
