// expect: undefined
// [dcl.type.cv]/4: a modification of a const member of a non-const object, by postfix ++
struct S { const int a; int b; };
int main() { S s{1, 2}; const_cast<int&>(s.a)++; return 0; }
