// expect: undefined
// [class.base.init]/18 (S75): a dynamic_cast whose operand is the object under construction, in a ctor-initializer before the
// mem-initializers for base classes have completed, to the constructor's own class ([expr.dynamic.cast]/3)
struct A { A(int x) : a(x) {} int a; };
struct B;
int f(B* p);
struct B : A { B() : A(f(this)) {} };
int f(B* p) { return dynamic_cast<B*>(p) ? 1 : 0; }
int main() {
  B b;
  return b.a - 1;
}
