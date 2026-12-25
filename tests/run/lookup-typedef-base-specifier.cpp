// expect: exit 4
// [class.derived.general]/2: a class-or-decltype may be a typedef-name for a class.
struct B { int v; };
typedef B BB;
struct D : BB { int w; };
int main() { D d{{4}, 1}; return d.v; }
