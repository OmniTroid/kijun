// expect: undefined: use of an object outside its lifetime [basic.life]
// [class.temporary]/6: a temporary bound to a reference parameter lasts until the end of
// the full-expression containing the call
const int& same(const int& v) { return v; }
int main() {
  const int& r = same(5);
  return r;
}
