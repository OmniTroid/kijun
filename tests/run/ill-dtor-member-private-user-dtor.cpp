// expect: ill-formed
// [class.dtor]/13, /15: the destructor of X calls the destructor of its member, which is private.
struct M { private: ~M() {} };
struct Y { M m; ~Y() {} };
int main() { return 0; }
