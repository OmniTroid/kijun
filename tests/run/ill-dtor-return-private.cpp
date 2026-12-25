// expect: ill-formed
// [stmt.return]/3: the destructor of the result object is potentially invoked in the function that
// returns it, which cannot name the private destructor.
class X { ~X() {} public: X() {} static X* none() { return nullptr; } };
X make() { return X(); }
int main() { return 0; }
