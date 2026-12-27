// expect: not in the reference yet
// [dcl.stc]/1, /3: thread_local with static, outside the subset
static thread_local int x = 1;
int main() { return x; }
