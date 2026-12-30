// expect: undefined
// [class.dtor]/18 (S64): an array delete expression invokes the destructor of an element whose lifetime an explicit
// destructor call ended
struct S { ~S() {} };
int main() { S* p = new S[2]; p[1].~S(); delete[] p; return 0; }
