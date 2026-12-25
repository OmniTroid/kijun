// expect: undefined: use of an object outside its lifetime [basic.life]
// [basic.life]: a pointer to a member of an object whose lifetime ended
struct S { int a; }; int* f() { S s{3}; return &s.a; } int main() { return *f(); }
