// expect: undefined
// [class.dtor]/18 (S63): the destructor the delete-expression invokes is invoked for an object whose lifetime an
// explicit destructor call ended
struct S { int v; ~S() {} };
int main() { S* p = new S; p->~S(); delete p; return 0; }
