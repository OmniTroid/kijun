// expect: exit 2
// [dcl.type.cv]/4: a const member function of a non-const object, whose `this` points to const
// ([expr.prim.this]/4), may modify the object through a const_cast: the object is not a const object
struct S { int a; void f() const { const_cast<S*>(this)->a = 2; } };
int main() {
  S{1}.f();
  S s{1};
  s.f();
  return s.a;
}
