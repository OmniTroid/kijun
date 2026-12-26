// expect: not in the reference yet
// [basic.start.static]/2: a block variable with static storage duration constant-initialized in the draft
#include <typeinfo>
int main() { static std::bad_typeid t; return 0; }
