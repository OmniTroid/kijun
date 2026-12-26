// expect: exit 21
// [except.ctor]/3: D's second base class subobject's member throws: its first base class subobject and
// the virtual base class subobject they share are destroyed; E's constructor body throws: its member,
// base class subobject and virtual base class subobject are destroyed, and E's destructor does not run.
extern "C" int putchar(int);
struct T { char c; T(char c) : c(c) { if (c == 'x') throw 1; putchar('+'); putchar(c); } ~T() { putchar('-'); putchar(c); } };
struct V { T v; V() : v('v') {} };
struct B1 : virtual V { T b; B1() : b('1') {} };
struct B2 : virtual V { T b; B2() : b('x') {} };
struct D : B1, B2 { T d; D() : d('d') {} };
struct E : B1 { T e; E() : e('e') { throw 2; } };
int main() {
  int r = 0;
  try { D d; } catch (int e) { r += e; putchar('!'); }
  putchar('|');
  try { E e; } catch (int e) { r += e * 10; putchar('!'); }
  return r;
}
