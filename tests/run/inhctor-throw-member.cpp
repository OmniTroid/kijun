// expect: exit 0
// [except.ctor]/3, [class.inhctor.init]/1, /3: a member's initialization throws after B's constructor completed:
// the B subobject, known to be initialized, is destroyed, and so is the member before it
extern "C" int putchar(int);
int thr() { throw 2; }
struct B { B(int) { putchar('b'); } ~B() { putchar('B'); } };
struct M { M() { putchar('m'); } ~M() { putchar('M'); } };
struct D : B { using B::B; M m; int y = thr(); };
int main() {
  try { D d(1); } catch (int) { putchar('h'); }
  putchar('\n');
  return 0;
}
