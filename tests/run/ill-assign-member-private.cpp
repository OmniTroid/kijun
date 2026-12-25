// expect: ill-formed
// [class.copy.assign]/7: a member whose copy assignment operator is inaccessible from the class makes the implicit one deleted
class M { M& operator=(const M&) { return *this; } public: int v; }; struct X { M m; }; int main() { X x, y; x.m.v = 1; y.m.v = 2; x = y; return x.m.v; }
