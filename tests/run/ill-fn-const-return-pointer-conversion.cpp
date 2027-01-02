// expect: ill-formed: line 5
// [dcl.fct]/1, [conv.ptr] (S93): `int(*)()` and `const int(*)()` are pointers to distinct function types, with no
// implicit conversion between them
int g() { return 1; }
int main() { const int (*p)() = g; return p(); }
