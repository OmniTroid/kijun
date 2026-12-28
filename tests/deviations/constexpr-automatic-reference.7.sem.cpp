// expect: exit 3
// [expr.const.init]/2, /3, [expr.dynamic.cast]/8, [dcl.constexpr]/6: a constexpr pointer at block scope to an automatic
// variable of the same function, by dynamic_cast to cv void of a pointer to its base class subobject (S50)
struct B { virtual void g() const {} };
struct D : B { };
int main() {
  constexpr D ld{};
  constexpr const void* v = dynamic_cast<const void*>(static_cast<const B*>(&ld));
  return v == &ld ? 3 : 0;
}
