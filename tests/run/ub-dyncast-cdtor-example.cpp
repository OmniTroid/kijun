// expect: undefined: the operand of a dynamic_cast refers to the object under construction or destruction and its static type is not a pointer to the constructor's or destructor's own class or one of its bases [class.cdtor]/6
// [class.cdtor]/6, its example's undefined cast: `a` has type A*, A not a base of B (the typeid lines left
// out). Clang and GCC give the A, whose own record of the dynamic type holds A.
struct V {
  virtual void f() {}
};
struct A : virtual V { };
struct B : virtual V {
  B(V*, A*);
};
struct D : A, B {
  D() : B((A*)this, this) { }
};
B::B(V* v, A* a) {
  dynamic_cast<B*>(v);          // well-defined: v of type V*, V base of B results in B*
  dynamic_cast<B*>(a);          // undefined behavior: a has type A*, A not a base of B
}
int main() { D d; return 0; }
