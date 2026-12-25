// expect: exit 43
// [class.static.data]/1: one static data member shared by every object of the class, not a
// subobject, so neither in the size nor in aggregate initialization ([dcl.init.aggr]/2); named
// as C::n, as a member of an object ([class.static.general]/1) and unqualified in a member
// function. /3: declared in the class, defined at namespace scope, where its initializer is
// in the scope of the class (a private constant found and accessible); it may have the class's
// own incomplete type there. /4: a const integral one initialized in its class is a constant
// (a case label); an inline one is defined in its class.
extern "C" int putchar(int);
struct S {
  int v;
  static int count;
  static S origin;
  static const int limit = 3;
  inline static int seen = 2;
  int bump() { count++; return count; }
private:
  static const int base = 10;
};
int S::count = base * 2;
S S::origin = {7};
const int S::limit;
int main() {
  S a{1}, b{2};
  a.bump();
  b.bump();
  S* p = &a;
  p->count += 1;
  int k = 0;
  switch (5) { case S::limit + 2: k = 1; break; default: k = 2; }
  int* q = &S::count;
  *q += 1;
  if (sizeof(S) != sizeof(int)) return 100;
  putchar('0' + S::origin.v);
  putchar('\n');
  return S::count + a.count - b.count + S::seen + S::origin.v + k + S::limit + 6;
}
