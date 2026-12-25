// expect: exit 255
// [dcl.ref], [dcl.init.ref]: lvalue references
int g = 10;
int& gr = g;
const int& gt = 7;                            // a temporary with static storage duration
void bump(int& x) { x++; }
int& pick(int& a, int& b, bool first) { return first ? a : b; }
int twice(const int& v) { return v + v; }
void swap(int*& p, int*& q) { int* t = p; p = q; q = t; }
int main() {
  int r = 0;
  int x = 1;
  int& rx = x;
  rx = 5;
  if (x == 5 && &rx == &x && sizeof rx == sizeof(int) && sizeof(int&) == sizeof(int)) r += 1;
  bump(x); bump(rx);
  if (x == 7) r += 2;
  int y = 2;
  pick(x, y, false) = 40;                     // [expr.call]/15: the call is an lvalue
  int& chosen = pick(x, y, true);
  chosen += 1;
  if (y == 40 && x == 8) r += 4;
  const int& c = x;                           // adds const
  const int& t = x + 100;                     // binds to a temporary that lives as long as t
  x = 9;
  if (c == 9 && t == 108) r += 8;
  if (twice(21) == 42 && twice(x) == 18) r += 16;   // a temporary for the argument
  int a[3] = {1, 2, 3};
  int& e = a[1];
  e = 20;
  int* p = &x;
  int* q = &y;
  swap(p, q);
  if (a[1] == 20 && p == &y && q == &x) r += 32;
  gr += 1;
  const long& wide = x;                       // converted: a temporary of type long
  x = 0;
  if (g == 11 && gt == 7 && wide == 9) r += 64;
  const int& z{};
  int* const& same = p;
  const int* const& adds = p;                 // reference-compatible: binds to p itself
  p = &x;
  if (z == 0 && same == &x && adds == &x) r += 128;
  return r;
}
