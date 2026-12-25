// expect: exit 255
// [class.union.anon]/1, /4, [dcl.init.aggr]/5, /6, [class.union.general]/6: anonymous union members
// of a class and anonymous union variables of a block
struct S {
  int tag;
  union { int i; float f; };
  union { char c; long l = 9; };     // at most one default member initializer each
  int get() const { return tag == 0 ? i : (int)f; }
};
int main() {
  int r = 0;
  S s = {0, {5}};                    // the first anonymous union from {5}, the second from {}
  if (s.i == 5 && s.get() == 5 && s.l == 9) r += 1;
  s.f = 2.5f;                        // begins the lifetime of the variant member f
  s.tag = 1;
  if (s.get() == 2) r += 2;
  S t{.tag = 2, .c = 'x'};           // a designator naming a member of an anonymous union
  if (t.c == 'x' && t.i == 0) r += 4;
  S u = s;
  if (u.f == 2.5f && u.tag == 1) r += 8;
  S d;                               // default-initialized: l from its default member initializer
  if (d.l == 9) r += 16;
  {
    union { int a; double b; };      // an anonymous union variable
    a = 3;
    if (a == 3) r += 32;
    b = 1.5;
    if (b == 1.5) r += 64;
  }
  if (sizeof(S) == 2 * sizeof(long)) r += 128;
  return r;
}
