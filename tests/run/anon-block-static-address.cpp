// expect: exit 3
// [class.union.anon]/1: the members of a static anonymous union of a block have one address
int* p() { static union { int n; float x; }; return &n; }
int main() { *p() = 3; return *p() + (p() == p() ? 0 : 1); }
