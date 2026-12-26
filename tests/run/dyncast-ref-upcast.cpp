// expect: exit 0
// [expr.dynamic.cast]/3, /4: to the same class, or to a base class, the implicit conversion of the
// reference binding B& b = d; (no run-time check, no polymorphic class, no <typeinfo>)
struct A { int a = 5; };
struct B : A { };
struct C : B { };
int main() {
  C c;
  A& a = dynamic_cast<A&>(c);
  const B& b = dynamic_cast<const B&>(c);
  C& s = dynamic_cast<C&>(c);
  const C& t = dynamic_cast<const C&>(c);
  return a.a == 5 && &b == &c && &s == &c && &t == &c ? 0 : 1;
}
