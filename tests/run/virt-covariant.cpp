// expect: exit 163
// [class.virtual]/8, /9: a covariant return type; called as the final overrider of A::f, the result is
// converted to X*, whose subobject is not at the address of the Y object (the Itanium C++ ABI puts it
// after the virtual table pointer), so the address changes; called as C::f it is not converted
struct X { int x = 1; };
struct Y : X { virtual int g() { return 2; } int y = 3; };
struct A { virtual X* f() { return 0; } };
struct C : A { Y yy; Y* f() override { return &yy; } };
int main() { C c; A& a = c; X* p = a.f(); Y* q = c.f(); return p->x * 10 + q->y + ((void*)p != (void*)q) * 100 + (p == q) * 50; }
