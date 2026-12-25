// expect: ill-formed
// [class.static.data]/2: an unnamed class has no static data member
struct { static int n; } u; int main() { return 0; }
