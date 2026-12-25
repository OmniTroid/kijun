// expect: ill-formed
// [class.dtor]/14, [class.temporary]: the prvalue X::make() is materialized in main for the member
// access and destroyed there, where the destructor is private.
class X { ~X() {} public: int v = 4; static X make() { return X(); } };
int main() { return X::make().v; }
