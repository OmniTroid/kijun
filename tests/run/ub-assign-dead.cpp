// expect: undefined: use of an object outside its lifetime [basic.life]
// [basic.life]/7: a user-provided assignment operator called for an object whose lifetime ended
struct S { int i; S& operator=(int x) { i = x; return *this; } }; int main() { S* p; { S s{1}; p = &s; } *p = 2; return 0; }
