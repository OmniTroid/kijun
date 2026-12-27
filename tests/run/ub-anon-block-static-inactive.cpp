// expect: undefined
// [basic.life]/8, [class.union.general]/2: a member of a static anonymous union of a block that is not
// active
int f() { static union { int n = 1; float x; }; return (int)x; }
int main() { return f(); }
