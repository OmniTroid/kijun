// expect: exit 5
// [class.copy.ctor]/10, /12 (S60): a union whose variant member's copy constructor is not trivial has a deleted defaulted
// copy constructor, but a user-provided one copies what it chooses
extern "C" int putchar(int);
struct S { S() { putchar('S'); } S(const S&) { putchar('c'); } ~S() { putchar('~'); } };
union U { S s; int i; U() : i(5) {} U(const U& o) : i(o.i) {} ~U() {} };
int main() {
  U u;
  U v = u;
  return v.i;
}
