// expect: exit 0
// [class.temporary]/6: forms nested: a static_cast over a member access of a temporary (the cast does not create a
// temporary: the reference binds the member), and a member access of a comma's right operand, a class prvalue
// materialized; a static_cast to const long& of the member converts to a temporary of its own, which is extended
// while the operand's temporary is not ("refers to the object designated by the operand")
extern "C" int putchar(int);
struct S { int v; ~S() { putchar(48 + v); } };
int main() {
  { const int& r = static_cast<const int&>(S{1}.v); putchar('|'); if (r != 1) return 1; }
  { const int& q = (S{2}, S{3}).v; putchar('|'); if (q != 3) return 2; }
  { const long& l = static_cast<const long&>(S{4}.v); putchar('|'); if (l != 4) return 3; }
  putchar('\n');
  return 0;
}
