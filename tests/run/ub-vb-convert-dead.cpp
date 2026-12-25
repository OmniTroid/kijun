// expect: undefined: a pointer to an object outside its lifetime converted to a pointer to a virtual base class or a base class of one [conv.ptr]/3, [basic.life]/7
// [conv.ptr]/3, [basic.life]/7: a pointer to an object whose lifetime has ended converted to a pointer to
// its virtual base class, which the record of the dynamic type says
struct V { int v; };
struct D : virtual V { int d; };
V* f(D* p) { return p; }
int main() { D* p; { D d; p = &d; } V* q = f(p); return q != 0; }
