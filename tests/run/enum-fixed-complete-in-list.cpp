// expect: exit 5
// [dcl.enum]/6: an enumeration whose underlying type is fixed is complete immediately after its
// enum-base, so its size is known in its own enumerator-list; a scoped one has the fixed underlying
// type int ([dcl.enum]/5).
enum E : char { a = sizeof(E) };
enum class F { b = sizeof(F) };
int main() {
  return a + static_cast<int>(F::b);
}
