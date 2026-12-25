// expect: not in the reference yet
// [stmt.switch]/1: an init-statement of a switch statement
int main() { switch (int x = 2; x) { case 2: return 5; } return 0; }
