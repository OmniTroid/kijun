// expect: ill-formed
// [class.dtor]/14, [class.temporary]/4: the temporary materialized for the member access is destroyed
// at the end of the full-expression, by a deleted destructor.
struct X { int v = 1; ~X() = delete; };
int main() { return X().v; }
