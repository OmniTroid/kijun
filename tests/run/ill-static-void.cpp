// expect: ill-formed
// [class.static.data]/3: a static data member may be incomplete, but not void
struct S { static void v; }; int main() { return 0; }
