// expect: ill-formed
// [class.protected]/1: a pointer to the protected member `x` of B formed in a member of D shall name
// it with a nested-name-specifier that denotes D or a class derived from D, not B
struct B { protected: int x = 3; };
struct D : B { static inline int B::* p = &B::x; };
int main() { D d; return d.*D::p; }
