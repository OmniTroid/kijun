// expect: exit 0
// [class.temporary]/6, [except.ctor]/2: an exception leaving the initialization of a reference after the temporary it
// extends is constructed destroys that temporary
extern "C" int putchar(int);
struct A { int a[2]; ~A() { putchar('a'); } };
int f() { throw 1; }
int main() {
  try { const int& r = A{{1, 2}}.a[f()]; return r; } catch (int) { putchar('c'); }
  putchar('\n');
  return 0;
}
