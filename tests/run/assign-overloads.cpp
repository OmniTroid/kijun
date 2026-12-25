// expect: exit 10
// [over.assign], [over.match.oper]/2: `x = y` chooses among the class's assignment operators
// by overload resolution. A standard conversion beats the converting constructor
// ([over.ics.rank]/2.1); a const member function assigns to a const object, and to a prvalue
// ([over.match.funcs.general]/4, /5). The right operand is sequenced before the left one, as
// for the built-in operator ([over.match.oper]/2, [expr.assign]/1).
extern "C" int putchar(int);
struct S {
  int v;
  S& operator=(const S& o) { putchar('c'); v = o.v; return *this; }
  S& operator=(int x) { putchar('i'); v = x; return *this; }
  void operator=(char) const { putchar('k'); }
};
S g;
S& get(char c) { putchar(c); return g; }
int pick(char c) { putchar(c); return 4; }
int main() {
  S a{1};
  a = 7;
  const S ca{2};
  ca = 'y';
  get('L') = pick('R');
  S b{3};
  get('l') = b;
  S{5} = a;
  putchar('\n');
  return a.v + g.v;
}
