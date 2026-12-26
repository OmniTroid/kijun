// expect: exit 0
// [class.inhctor.init]/1, its first example made to run without the ellipsis: B1 is initialized by B1(2, 3, 4),
// then d.x is default-initialized and d.y by get()
extern "C" int putchar(int);
struct B1 { int s; B1(int a, int b, int c) : s(a + b + c) { putchar('B'); } };
int get() { putchar('g'); return 5; }
struct D1 : B1 { using B1::B1; int x; int y = get(); };
int main() { D1 d(2, 3, 4); putchar('\n'); return d.s == 9 && d.y == 5 ? 0 : 1; }
