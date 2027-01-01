// expect: exit 7
// [class.base.init]/7, [dcl.init.general]/5, /8 (S83): `u()` value-initializes the union member: zero-initialized, its padding
// bits zero and its first member, of an empty class, zero-initialized (active); byte 0 of the union holds no scalar, padding, read
// through unsigned char
struct E { };
union U { E e; int i; };
struct T { U u; T() : u() {} };
int main() {
  T t;
  unsigned char* p = static_cast<unsigned char*>(static_cast<void*>(&t.u));
  return *p + 7;
}
