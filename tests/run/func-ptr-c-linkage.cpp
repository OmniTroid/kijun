// expect: exit 0
// [dcl.link]/1, /5 (S92): in a linkage-specification the function types of the declarators have C language linkage, so a
// pointer declared there holds a C function's address
extern "C" {
  int c(int x) { return x + 1; }
  typedef int (*CF)(int);
  int (*pc)(int) = c;
}
CF q = c;
int main() { return pc(1) + q(2) == 5 ? 0 : 1; }
