// expect: ill-formed
// [class.union.general]/4: a union with a member of reference type
int g; union U { int& r; }; int main() { return 0; }
