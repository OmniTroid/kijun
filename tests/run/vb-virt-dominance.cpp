// expect: exit 2
// [class.virtual]/2: B1::f overrides V::f; through B2's A the V subobject has V::f, whose subobject (the
// shared V) is a base class subobject of B1, so B1::f overrides it there too and is the one final
// overrider; a call through V* runs it.
struct V { virtual int f() { return 1; } };
struct A : virtual V { };
struct B1 : A { int f() { return 2; } };
struct B2 : A { };
struct D : B1, B2 { };
int main() { D d; V* v = &d; B2* b = &d; return v->f() == b->f() ? v->f() : 9; }
