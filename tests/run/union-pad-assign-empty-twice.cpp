// expect: exit 8
// [class.union.general]/5 (S87): a second assignment to the active member creates nothing (`u.e` is within its lifetime, so its
// modification has defined behavior), so its byte keeps the value 1 the first creation gave it. Before S87 a stop
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
int main() { U u; u.i = 1; u.e = E(); u.e = E(); return rd(&u) + 7; }
