// expect: ill-formed
// [over.match.oper]/2: a class has no compound assignment operator here
struct S { int i; }; int main() { S a{1}, b{2}; a += b; return a.i; }
