// expect: undefined: use of an object outside its lifetime [basic.life]
// [basic.life]/8: the read of a local of a function whose call has ended, through the reference it returned (S54: through
// a reference local; `return x;` would be ill-formed, `x` being move-eligible, [expr.prim.id.unqual]/15)
int& local() { int x = 3; int& q = x; return q; }
int main() { return local(); }
