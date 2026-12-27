// expect: undefined
// [dcl.type.cv]/4: a modification of a const block variable with static storage duration, by ++
int main() { static const int s = 1; ++const_cast<int&>(s); return 0; }
