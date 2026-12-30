// expect: exit 4
// [expr.new]/1's note, [expr.delete]/2's note (S63): a const allocated type; a pointer to const is the operand of the
// delete-expression without casting away constness
struct S { int v; };
const S* make() { return new const S{4}; }
int main() { const S* p = make(); int r = p->v; delete p; return r; }
