// expect: ill-formed
// [basic.def]/5: an object of incomplete type
struct S; S s; int main() { return 0; }
