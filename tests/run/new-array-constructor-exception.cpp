// expect: exit 3
// [expr.new]/27, [except.ctor]/3 (S64): the constructor of the third element throws: the two elements already constructed
// are destroyed in the reverse order of their construction, the storage deallocated, and the handler reached
extern "C" int putchar(int);
struct S { int i; S() : i(n++) { if (i == 2) throw 7; putchar('a' + i); } ~S() { putchar('A' + i); } static int n; };
int S::n = 0;
int main() {
  try { S* p = new S[4]; delete[] p; } catch (int k) { putchar('h'); putchar('\n'); return k - 4; }
  return 0;
}
// output: abBAh
