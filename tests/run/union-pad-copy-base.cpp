// expect: exit 9
// [class.copy.ctor]/16, [class.copy.assign]/13 (S88): a base class with a union member: the derived class's copy and the copy of its
// base class subobject (slicing). Clang 21 and GCC 16 exit 9
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
struct B { U u; };
struct D : B { int k; };
int main() { D d; d.u.i = 1; d.u.e = E(); d.k = 0; D d2 = d; B b = d; return rd(&d2) + rd(&b) + 7; }
