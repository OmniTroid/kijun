// expect: exit 7
// [expr.const.cast]/3: pointers to a class, to void, and the null pointer value to the null pointer value
struct S { int a; };
S s{7};
int main() {
  const S* cs = &s;
  S* p = const_cast<S*>(cs);
  const void* cv = &s;
  void* v = const_cast<void*>(cv);
  const int* n = nullptr;
  int* q = const_cast<int*>(n);
  return v == p && q == nullptr ? p->a : 0;
}
