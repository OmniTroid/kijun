// expect: not in the reference yet
// [expr.cast]/4: (int&)l for a long l is, by the order of the list, a static_cast to const int& binding a temporary
// followed by a const_cast, before a reinterpret_cast; CWG 2878 (open) questions that model for C-style casts to
// reference types, and Clang and GCC reinterpret (MODEL.md 14 [I])
long l = 5;
int main() { int& r = (int&)l; r = 2; return l - 2; }
