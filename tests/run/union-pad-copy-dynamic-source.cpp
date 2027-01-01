// expect: exit 8
// [class.copy.ctor]/16, [class.copy.assign]/13 (S88): a source with dynamic storage duration whose member changed, and a value-
// initialized one (`new U()`, zero padding). Clang 21 and GCC 16 exit 8
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
int main() { U* p = new U; p->i = 1; p->e = E(); U* q = new U(); U v = *p; U w = *q; int r = rd(&v) + rd(&w) + 7; delete p; delete q; return r; }
