// expect: exit 0
// [expr.const.const]/4: the call's result is indeterminate, so the initializer is no constant expression and `g` is
// dynamically initialized ([basic.start.static]/2), with the indeterminate value ([basic.indet]/2)
constexpr unsigned char h() { unsigned char* p = new unsigned char; unsigned char c = *p; delete p; return c; }
unsigned char g = h();
int main() { unsigned char d = g; (void)d; return 0; }
