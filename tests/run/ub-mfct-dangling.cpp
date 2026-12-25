// expect: undefined: use of an object outside its lifetime [basic.life]
// [basic.life]/7: a member function called through a pointer to an object whose lifetime ended
struct S { int v; int get() const { return 1; } }; int main() { S* p; { S s{1}; p = &s; } return p->get(); }
