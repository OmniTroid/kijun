// expect: exit 3
// [basic.stc.dynamic.allocation]/2 (S67): a request for zero size returns a non-null pointer value different from any
// previously returned value
int main() {
  void* p = operator new(0);
  void* q = operator new(0);
  int r = (p != q && p != nullptr && q != nullptr) ? 3 : 4;
  operator delete(p);
  operator delete(q);
  return r;
}
