// expect: exit 0
// [except.ctor]/3 and its note (S60): a variant member a mem-initializer nominates, of a union and of an anonymous union
// member, and one with a default member initializer, is known to be initialized: destroyed when the constructor's
// initialization is terminated by an exception
extern "C" int putchar(int);
struct S { S() { putchar('S'); } ~S() { putchar('~'); } };
struct T { T() { throw 1; } };
union U { S s; int i; U() : s() { throw 2; } ~U() {} };
struct X { union { S s; int i; }; T t; X() : s(), t() {} ~X() {} };
struct Y { union { S s = S(); int i; }; T t; Y() {} ~Y() {} };
int main() {
  try { U u; } catch (int) { putchar('a'); }
  try { X x; } catch (int) { putchar('b'); }
  try { Y y; } catch (int) { putchar('c'); }
  putchar('\n');
}
