// expect: ill-formed
// [class.dtor]/13: D's destructor calls B's, as if by a qualified name, so a pure virtual destructor is potentially invoked
// and needs a definition ([class.abstract]/2, [basic.def.odr]/9, /12; [class.dtor]/12)
struct B { virtual ~B() = 0; };
struct D : B { };
int main() { D d; return 0; }
