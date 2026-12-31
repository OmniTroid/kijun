// expect: exit 6
// [class.bit]/1, [dcl.enum]/9 (S81): a bit-field of an enumeration type holds the value of its underlying type (6, bits 110)
enum E { x, y, z = 6 };
struct S { E e : 3; };
S s{z};
int main() { return *static_cast<unsigned char*>(static_cast<void*>(&s)); }
