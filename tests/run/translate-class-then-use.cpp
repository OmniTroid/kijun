// expect: exit 9
// [lex.phases]/1, phase 7, [class.mem.general]/7: a class is analyzed at its closing brace, after
// the complete-class contexts of it and of its nested classes, and before the declarations after it
struct A {
  int f() { return g() + n.v; }
  int g() { return k; }
  struct N { int v = k * 2; };
  N n;
  static const int k = 3;
};
A a;
int main() { return a.f(); }
