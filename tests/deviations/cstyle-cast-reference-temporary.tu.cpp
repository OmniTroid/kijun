// [expr.cast]/4: (int&)1 is not a const_cast (/4: of an lvalue) nor a static_cast (`int& t(1);` is ill-formed), but a
// static_cast to const int& followed by a const_cast, the only intermediate type (CWG 2878, open)
int main() { int& r = (int&)1; return r - 1; }
