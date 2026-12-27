// expect: exit 3
// [conv.ptr]/3, [expr.add]/4, [basic.start.static]/2: pointer arithmetic on a converted pointer, and the conversion
// of an element of a static array, are constant initialization (S46).
struct B { int b; };
struct D : B { int d; };
int f();
int x = f();
D d;
D arr[3];
B* q = static_cast<B*>(&d) + 0;
B* e = arr + 2;
int f() { return (q == static_cast<B*>(&d)) + 2 * (e == static_cast<B*>(&arr[2])); }
int main() { return x; }
