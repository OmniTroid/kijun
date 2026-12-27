// expect: ill-formed
// [class.union.anon]/1: only public non-static data members, no static data member
static union { int a; static int b; };
int main() { return 0; }
