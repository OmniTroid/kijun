// expect: not in the reference yet
// [namespace.udecl]/13, [class.inhctor.init]: inheriting constructors from two base classes, the calls
// selecting one of each
struct B1 { int a; B1(int x) : a(x) { } B1() : a(0) { } };
struct B2 { int b; B2(char c) : b(c) { } B2() : b(0) { } };
struct D : B1, B2 {
  using B1::B1;
  using B2::B2;
};
int main() {
  D d(3);
  D e('a');
  return d.a == 3 && e.b == 'a' ? 0 : 1;
}
