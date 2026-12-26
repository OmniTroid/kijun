// expect: ill-formed
// [class.inhctor.init]/1, its first example: D1 e; D1 has no default constructor
struct B1 { B1(int, int, int) { } };
int get() { return 5; }
struct D1 : B1 { using B1::B1; int x; int y = get(); };
int main() { D1 e; return 0; }
