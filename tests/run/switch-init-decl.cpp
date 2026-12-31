// expect: exit 5
// [stmt.switch]/7: an init-statement of a switch statement (S79; before, a stop)
int main() { switch (int x = 2; x) { case 2: return 5 + x - 2; } return 0; }
