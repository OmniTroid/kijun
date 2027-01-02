// expect: exit 6
// [dcl.fct]/5 (S93): array parameters of a constructor, a member function and a static member function
struct S {
  int v;
  S(int a[2]) : v(a[1]) {}
  int m(int a[]) { return a[0] + v; }
  static int s(const int a[3]) { return a[2]; }
};
int main() { int x[3] = {1, 2, 3}; S s(x); return s.m(x) + S::s(x); }
