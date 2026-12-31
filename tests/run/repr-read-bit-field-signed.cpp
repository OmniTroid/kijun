// expect: exit 7
// [class.bit]/1, [basic.fundamental]/3 (S81): a signed bit-field of width 3 holding -1, its bits the two's complement 111
struct S { int a : 3; };
S s{-1};
int main() { return *static_cast<unsigned char*>(static_cast<void*>(&s)); }
