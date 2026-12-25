// expect: exit 7
// The initializations of the members happen in declaration order, explicit ones and default
// member initializers alike ([dcl.init.aggr]/8, [class.base.init]/13); output shows the order
extern "C" int putchar(int);
int note(int c) { putchar(c); return c; }
struct S {
  int a = note('a');
  int b = note('b');
  int c = note('c');
};
int main() {
  int r = 0;
  S s;
  putchar('\n');
  S t = {note('A')};
  putchar('\n');
  S u{.b = note('B')};
  putchar('\n');
  if (s.a == 'a' && t.a == 'A' && t.b == 'b') r += 1;
  if (u.a == 'a' && u.b == 'B' && u.c == 'c') r += 2;
  S arr[2] = {};
  putchar('\n');
  if (arr[1].c == 'c') r += 4;
  return r;
}
