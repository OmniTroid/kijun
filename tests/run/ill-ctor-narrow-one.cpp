// expect: ill-formed
// [dcl.init.list]/3.7: narrowing is checked on the selected constructor, not in overload resolution
struct S { int a; S(int x) : a(x) {} }; int main() { S s{1.5}; return s.a; }
