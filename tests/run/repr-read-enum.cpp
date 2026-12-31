// expect: exit 44
// [basic.lval]/11, [conv.lval]/3.4 (CWG2901), [dcl.enum]/9 (S80): an enumeration object read through unsigned char: the value of
// type unsigned char congruent to its value 300 modulo 256, byte 0 of its representation (its underlying type's)
enum E { a = 300 };
int main() { E e = a; return *static_cast<unsigned char*>(static_cast<void*>(&e)); }
