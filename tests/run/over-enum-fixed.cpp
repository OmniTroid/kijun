// expect: exit 112
// [over.ics.rank]/4.2: the promotion of an enumeration with a fixed underlying type to that type
// beats the one to the promoted underlying type ([conv.prom]/4); without a fixed underlying type an
// unscoped enumeration promotes to int (/3), which beats a conversion to long
enum E : short { e };
enum F { f0 };
int f(short) { return 1; }
int f(int) { return 2; }
int g(int) { return 10; }
int g(long) { return 20; }
int h(long) { return 100; }
int h(int) { return 100; }
int main() { return f(e) + g(f0) + h(e) + 1; }
