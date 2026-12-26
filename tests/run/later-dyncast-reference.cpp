// expect: not in the reference yet
// [expr.dynamic.cast]/2, /10: a dynamic_cast to a reference type, which throws std::bad_cast on failure,
// needs exceptions (MODEL.md 14)
struct A { virtual ~A() {} }; struct D : A { };
int main() { D d; A& a = d; D& r = dynamic_cast<D&>(a); return &r != &d; }
