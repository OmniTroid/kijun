// expect: exit 0
// [expr.new]/6, /8, [expr.delete]/2 (S64): a bound of zero allocates an array with no elements: the result is not the null
// pointer value, no constructor or destructor runs, and an array delete expression deletes it; with a constant bound
// (/6's `new float[0]`) and one evaluated at run time
extern "C" int putchar(int);
struct S { S() { putchar('c'); } ~S() { putchar('d'); } };
int main() {
  int* p = new int[0];
  int n = 0;
  S* q = new S[n];
  bool r = p != nullptr && q != nullptr;
  delete[] p; delete[] q;
  return r ? 0 : 1;
}
