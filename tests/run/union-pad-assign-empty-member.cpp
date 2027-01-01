// expect: exit 8
// [class.union.general]/5, [obj.lifetime]/5, [basic.indet]/1 (S87; MODEL.md 9.1's S87 [D], 9.4's S87 [I]): `u.e = E()` while `u.i`
// is active implicitly creates `u.e` in its storage, "no initialization is performed", so its object representation is the
// contents of the storage before its creation (S84's reading (a) of [obj.lifetime]/5 extended): its byte, padding of the empty
// class, was byte 0 of `u.i`'s value, 1. Before S87 a stop (the union's bytes not known after its active member changed)
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
int main() { U u; u.i = 1; u.e = E(); return rd(&u) + 7; }
