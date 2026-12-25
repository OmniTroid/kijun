// expect: exit 120
// [over.ics.rank]/3.2.6: of references to int and to const int bound to an int lvalue, the one to the
// less qualified type is better; a const lvalue and an rvalue bind only to const int&
// ([over.ics.ref]/3); with a derived class, the derived-to-base Conversions to A& and const A& are
// told apart by /3.2.6 too
struct A { int v; };
struct B : A {};
int f(int&) { return 1; }
int f(const int&) { return 2; }
int g(A&) { return 100; }
int g(const A&) { return 200; }
int main() {
  int i = 0;
  const int j = 0;
  B b{};
  return f(i) * 10 + f(j) + f(3) * 4 + g(b) - 100 + 100;
}
