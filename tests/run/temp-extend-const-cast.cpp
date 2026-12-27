// expect: exit 0
// [class.temporary]/6: a const_cast converting, without a user-defined conversion, a glvalue operand that is a
// temporary expression (a static_cast's result) to a glvalue referring to its object: the temporary is extended
extern "C" int putchar(int);
struct S { int v; ~S() { putchar(48 + v); } };
int main() {
  {
    const S& r = const_cast<const S&>(static_cast<const S&>(S{1}));
    putchar('|');
    if (r.v != 1) return 1;
  }
  putchar('\n');
  return 0;
}
