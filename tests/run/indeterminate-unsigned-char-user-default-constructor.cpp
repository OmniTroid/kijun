// expect: exit 0
// [basic.indet]/2, [class.copy.ctor]/14: a user-provided default constructor leaves the unsigned char member of an object
// with dynamic storage duration indeterminate; the implicit copy constructor and copy assignment carry it
struct S { unsigned char c; S() {} };
int main() { S* p = new S; S q(*p); S r; r = q; delete p; return 0; }
