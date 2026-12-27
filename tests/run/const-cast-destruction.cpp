// expect: exit 27
// [class.dtor]/5: const semantics are not applied on an object under destruction: the destructor of a const object,
// and of each element of a const array, may modify it
int out;
struct S {
  int a;
  S() : a(1) {}
  ~S() { a = 9; out += a; }
};
int main() {
  { const S s; }
  { const S a[2]; }
  return out;
}
