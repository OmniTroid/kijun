// expect: exit 0
// [class.copy.ctor]/15 (S91): the implicit move constructor of the most derived class moves its virtual base class
// subobject once
extern "C" int putchar(int);
struct V { int x = 1; V() {} V(const V& o) : x(o.x) { putchar(67); } V(V&& o) : x(o.x) { putchar(86); } };
struct A : virtual V { }; struct B : virtual V { };
struct C : A, B { };
int main() { C a; C b = static_cast<C&&>(a); putchar(10); return b.x - 1; }
