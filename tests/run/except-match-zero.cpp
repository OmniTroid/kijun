// expect: exit 235
// [except.handle]/3 and its note: `throw 0` does not match a handler of pointer type; a std::nullptr_t
// matches a pointer and a pointer to member, by reference to const too.
int f() { try { throw 0; } catch (int*) { return 1; } catch (int) { return 2; } return 0; }
int g() { try { throw nullptr; } catch (int*) { return 3; } catch (...) { return 4; } return 0; }
struct B { int m; };
int h() { try { throw nullptr; } catch (int B::* const &p) { return p == nullptr ? 5 : 9; } catch (...) { return 6; } return 0; }
int main() { return f() * 100 + g() * 10 + h(); }
