// expect: ill-formed
// [class.access.general]/1: the selected assignment operator is private
class S { S& operator=(const S&) { return *this; } public: int v; }; int main() { S a, b; a.v = 1; b.v = 2; a = b; return a.v; }
