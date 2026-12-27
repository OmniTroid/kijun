// expect: exit 7
// [stmt.label]/2, [stmt.switch]/2, [expr.const.core]/2: case labels from members of class temporaries (S48; before S48
// called ill-formed)
struct S { int v; int w; };
union U { int a; long b; };
int f(int x) {
  switch (x) {
    case S{0, 1}.w: return 3;
    case U{.b = 2}.b: return 4;
    default: return 0;
  }
}
int main() { return f(1) + f(2) + f(5); }
