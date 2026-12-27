// expect: exit 2
// [dcl.constexpr]/6: a constexpr pointer to data member
struct S { int a, b; };
constexpr int S::* m = &S::b;
int main() {
  S s{1, 2};
  constexpr int S::* z = nullptr;
  return z == nullptr ? s.*m : 0;
}
