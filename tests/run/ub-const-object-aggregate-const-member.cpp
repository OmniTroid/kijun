// expect: undefined
// [dcl.type.cv]/4: a modification of a const member of an aggregate, initialized, modified during the aggregate initialization of a later member
struct S { const int a; int b; };
int main() { S s = {1, (const_cast<int&>(s.a) = 5, 2)}; return s.a; }
