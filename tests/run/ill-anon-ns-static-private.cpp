// expect: ill-formed
// [class.union.anon]/1: only public non-static data members
static union { int a; private: int b; };
int main() { return 0; }
