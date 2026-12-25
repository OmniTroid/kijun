// expect: not in the reference yet
// [over.oper.general], [over.binary]: an operator function other than the assignment operator
struct S { int v; int operator+(S o) const { return v + o.v; } };
int main() { S a{1}, b{2}; return a + b; }
