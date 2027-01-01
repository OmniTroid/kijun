// expect: exit 0
// [basic.def.odr]/9, /12, [class.dtor]/13: the implicitly declared destructor of T is not odr-used (T is not polymorphic and
// no object of T is created or destroyed), so it is not implicitly defined and invokes no ~S (S89)
struct S { ~S(); };
struct T { S s; };
int main() { return 0; }
