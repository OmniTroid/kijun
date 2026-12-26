// expect: ill-formed
// [enum.udecl]/1, [basic.lookup.general]/4, /1: type-only lookup does not find a namespace: nothing is found
namespace N {}
using enum N;
int main() {}
