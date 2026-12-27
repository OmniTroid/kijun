// expect: exit 3
// [expr.cast]/4: const void* to int* is static_cast<const int*> ([expr.static.cast]/12) followed by const_cast<int*>
const int c = 3;
int main() {
  const void* pcv = &c;
  int* p = (int*)pcv;
  return *p;
}
