// expect: ill-formed
// [class.static.general]/2: static only in member-declarations of the member-specification
struct S { static int x; };
static int S::x = 1;
int main() { return S::x; }
