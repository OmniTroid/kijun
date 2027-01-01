// expect: exit 9
// [except.throw]/3, [except.handle]/15: the exception object copy-initialized from `u`, and a handler's variable of type `U` from
// the exception object. Clang 21 and GCC 16 exit 9
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
int g() { U u; u.i = 1; u.e = E(); try { throw u; } catch (U& x) { return rd(&x); } return 5; }
int main() { U u; u.i = 1; u.e = E(); try { throw u; } catch (U x) { return rd(&x) + g() + 7; } return 0; }
