// expect: exit 9
// [expr.cond]/4: an lvalue conditional of type `U` copied, and a copy through a reference. Clang 21 and GCC 16 exit 9
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
bool b = true;
int main() { U u; u.i = 1; u.e = E(); U v; v.i = 3; U w = b ? u : v; U& r = u; U x = r; return rd(&w) + rd(&x) + 7; }
