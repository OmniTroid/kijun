// expect: exit 0
// DESIGN.md component 1 (S75): the policy aligns an array new-expression's array of unsigned char to the default new alignment
// (16), more than [expr.new] guarantees for an array of 4 bytes (4): the pointer to double converted from void* to its start
// is then not unspecified ([expr.static.cast]/12), and converts back to the same address ([expr.static.cast]/12, /13)
int main() {
  unsigned char* b = new unsigned char[4];
  double* d = static_cast<double*>(static_cast<void*>(b));
  bool same = static_cast<void*>(d) == static_cast<void*>(b);
  delete[] b;
  return same ? 0 : 1;
}
