// expect: exit 31
// [class.bit]/4 (and its example), [conv.prom]/5 (note): bit-fields of enumeration and bool type
enum BOOL { FALSE = 0, TRUE = 1 };
enum Color { red, green, blue, white };
enum class Small : unsigned char { a, b, c };
struct A { BOOL b : 1; Color c : 2; Small s : 2; bool f : 1; };
A g;
int main() {
  int r = 0;
  g.b = TRUE;
  if (g.b == TRUE) r += 1;
  g.c = white;
  if (g.c == white && g.c + 1 == 4) r += 2;
  g.s = Small::c;
  if (g.s == Small::c) r += 4;
  g.f = true;
  if (g.f && g.f + g.f == 2) r += 8;
  switch (g.c) { case white: r += 16; break; default: break; }
  return r;
}
