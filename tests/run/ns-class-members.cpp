// expect: exit 0
// [class.mem], [namespace.def.general]: a class of a namespace with constructors, a destructor,
// static members, member types and an out-of-namespace definition of its constructor
extern "C" int putchar(int);
namespace N {
  int count = 0;
  struct C {
    typedef int T;
    static int made;
    T v;
    C(T x);
    ~C() { --count; }
    struct In { T w = 2; };
  };
  int C::made = 0;
}
N::C::C(T x) : v(x) { ++made; ++count; }
int main() {
  {
    N::C a(1), b(2);
    N::C::In i;
    if (N::count != 2 || N::C::made != 2) return 1;
    if (a.v + b.v + i.w != 5) return 2;
  }
  if (N::count != 0) return 3;
  putchar('o'); putchar('\n');
  return 0;
}
