// expect: ill-formed
// [basic.link]/11: the definition of a static data member has the type of its declaration
struct S { static int n; }; long S::n = 2; int main() { return 0; }
