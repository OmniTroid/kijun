// expect: exit 0
// [dcl.typedef]/4: classes and enumerations defined in typedef declarations at block scope: in a function,
// a nested block, a for statement's body, a member function and a member function of a local class, used
// as local classes ([class.local]); a member class of one, and a local class's member typedef of a class
typedef struct { int g; } G;
struct H {
  int m() {
    typedef struct { int a; } L;
    L l{4};
    return l.a;
  }
};
int f(int k) {
  typedef struct { int a; int b; } L;
  L l{k, 2 * k};
  int s = l.a + l.b;
  {
    typedef struct { L inner; int c; } M;
    M m{l, 1};
    s += m.inner.b + m.c;
  }
  for (int i = 0; i < 2; i++) {
    typedef enum { zero, one } E;
    E e = i == 0 ? zero : one;
    s += e;
  }
  struct Loc {
    typedef struct { int x; } In;
    int get() { In in{5}; return in.x; }
  };
  typedef struct { struct Part { int p; } part; } W;
  W w{{6}};
  return s + Loc().get() + w.part.p;
}
int main() {
  G g{1};
  // f(3) = 3 + 6 + 6 + 1 + 0 + 1 + 5 + 6 = 28
  return f(3) + H().m() + g.g == 33 ? 0 : 1;
}
