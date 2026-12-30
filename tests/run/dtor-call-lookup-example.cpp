// expect: exit 0
// [basic.lookup.qual.general]/4 (S61): its example. `I` is looked up in the scope of `C` (the nested-name-specifier's own
// nested-name-specifier); `I2` by unqualified lookup; `AB` names `A`, whose destructor is called (here for a variant member,
// with no implicit destruction after it)
extern "C" int putchar(int);
struct C { typedef int I; };
typedef int I1, I2;
struct A { A() {} ~A() { putchar('a'); } };
typedef A AB;
union UA { A a; int i; UA() : a() {} ~UA() {} };
int main() {
  int x = 0;
  int* p = &x;
  int* q = &x;
  p->C::I::~I();
  q->I1::~I2();
  UA u;
  AB* pa = &u.a;
  pa->AB::~AB();
  u.i = 0;
  return u.i;
}
