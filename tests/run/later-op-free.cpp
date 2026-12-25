// expect: not in the reference yet
// [over.oper.general]: an operator function that is not a member
struct S { int v; };
int operator+(S a, S b) { return a.v + b.v; }
int main() { S a{1}, b{2}; return a + b; }
