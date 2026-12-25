// expect: undefined
// [basic.life]/7: a virtual call through a V* to the virtual base class subobject of an object whose
// lifetime has ended.
struct V { virtual int f() { return 1; } };
struct A : virtual V { int f() override { return 2; } };
V* p;
void g() { A a; p = &a; }
int main() { g(); return p->f(); }
