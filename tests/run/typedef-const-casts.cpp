// expect: exit 0
// [expr.static.cast]/4, [expr.cast], [expr.type.conv]/2, [expr.type]/2: a cast or a functional-notation
// conversion to a type alias of a const-qualified type: of a non-class type a prvalue of the type without
// const, of a class type a prvalue of type `const S`, whose const member functions are selected
// (`static_cast<const S>`, `(const S)`, `CS(s)`, `CS{...}`, `CS()`, `CS(a, b)`), which initializes an `S`
typedef const int CI;
struct S {
  int a;
  int f() const { return a + 1; }
  int f() { return a; }
};
typedef const S CS;
struct U {
  int a;
  U() : a(3) {}
  U(int x, int y) : a(x + y) {}
  int g() const { return a; }
  int g() { return 100; }
};
typedef const U CU;
int main() {
  int x = 3;
  S s{4};
  int i = static_cast<CI>(x) + CI(x) + CI{x} + (CI)x;          // 12
  int j = static_cast<const S>(s).f() + ((const S)s).f() + CS(s).f() + CS{s}.f() + CS{1}.f() + CS().f();   // 5+5+5+5+2+1
  int k = CU().g() + CU(1, 2).g() + CU{1, 2}.g();               // 3+3+3
  S t = static_cast<const S>(s);
  t.a = 5;
  const S& r = CS{2};
  return i + j + k + t.a + r.a - 51;
}
