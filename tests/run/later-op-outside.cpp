// expect: not in the reference yet
// [over.oper.general], [class.mfct]/2: an operator function defined outside its class
struct S { int v; bool operator==(const S&) const; };
bool S::operator==(const S& o) const { return v == o.v; }
int main() { S a{1}, b{1}; return a == b; }
