// expect: undefined
// [new.delete.single]/10 (S63): a second delete-expression of the same pointer, a class type
struct S { S() {} ~S() {} };
int main() { S* p = new S; S* q = p; delete p; delete q; return 0; }
