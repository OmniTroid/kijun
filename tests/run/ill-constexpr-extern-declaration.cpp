// expect: ill-formed
// [dcl.constexpr]/1's example: `extern constexpr int memsz;` (not a definition, [basic.def]/2)
extern constexpr int memsz;
int main() { return 0; }
