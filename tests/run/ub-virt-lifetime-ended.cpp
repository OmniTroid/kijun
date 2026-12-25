// expect: undefined
// [basic.life]/7: a member function called through a pointer to an object whose lifetime has ended
struct A { virtual int f() { return 1; } };
A* p;
int g() { A a; p = &a; return 0; }
int main() { g(); return p->f(); }
