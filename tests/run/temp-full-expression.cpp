// expect: exit 12
// [class.temporary]/4: temporaries live until the end of the full-expression
const int& same(const int& v) { return v; }
int main() { return same(5) + same(7); }
