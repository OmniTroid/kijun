// expect: exit 31
// [class.pre]/1, [dcl.enum]/5, [basic.link]/8, [class.mem.general]/11: classes and enumerations
// declared in member function bodies, which are parsed once the outermost class is complete, are
// entities of the block scopes of those bodies: of one name in two bodies, distinct
struct Outer {
  int f() const {
    struct L { int a; };
    enum E { e1 = 3 };
    L l = {e1};
    return l.a + (int)sizeof(L);
  }
  struct Inner {
    int g() const {
      struct L { char c[5]; };
      enum E : char { e1 = 7 };
      L l = {{'a', 'b', 'c', 'd', 'e'}};
      return l.c[4] == 'e' ? (int)sizeof(L) + e1 + (int)sizeof(E) : 0;
    }
  };
  int h() const {
    struct L;
    struct L { long m; };
    L x = {9};
    return (int)x.m;
  }
};
int main() {
  int r = 0;
  Outer o;
  Outer::Inner i;
  if (o.f() == 3 + (int)sizeof(int)) r += 1;
  if (i.g() == 5 + 7 + 1) r += 2;
  if (o.h() == 9) r += 4;
  struct L { int p, q; };
  if (sizeof(L) == 2 * sizeof(int)) r += 8;
  enum E { e1 = 11 };
  if (e1 == 11) r += 16;
  return r;
}
