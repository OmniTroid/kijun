// expect: ill-formed
// [class.base.init]/14: a non-delegating constructor potentially invokes the destructor of each
// subobject of class type; X() cannot name M's private destructor.
struct M { private: ~M() {} };
struct X { M m; X() {} };
int main() { return 0; }
