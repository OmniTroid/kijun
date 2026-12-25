// expect: exit 39
// [over.assign], [over.match.oper]/3: `x = y` is overload resolution among the class's assignment
// operators with the implied object argument x ([over.match.funcs.general]/4) and y: an exact match,
// a promotion, a user-defined conversion against the copy assignment operator's identity.
extern "C" int putchar(int);
struct Y { int v; };
struct X {
  int k = 0;
  X& operator=(int) { k += 1; return *this; }
  X& operator=(double) { k += 10; return *this; }
  X& operator=(const Y& y) { k += y.v; return *this; }
  X& operator=(const X& o) { k += 100 * o.k; return *this; }
};
int main() {
  X x;
  x = 1;            // operator=(int)
  x = 1.5f;         // operator=(double), a promotion
  x = 'c';          // operator=(int), a promotion
  Y y{20};
  x = y;            // operator=(const Y&)
  x = {5};          // operator=(int): identity, better than X or Y from {5}
  x = Y{7};         // operator=(const Y&), the reference to const binding the prvalue
  return x.k - 1;
}
