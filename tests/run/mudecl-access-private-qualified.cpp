// expect: exit 0
// [class.access.base]/5: x named in A is A's public member, whatever access B's using-declaration gives
// it as a member of B
struct A { int x = 0; };
struct B : A {
private:
  using A::x;
};
int main() {
  B b;
  b.A::x = 2;
  return b.A::x == 2 ? 0 : 1;
}
