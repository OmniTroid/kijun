// expect: exit 0
// [class.union.general]/2, [basic.indet]/1 (S81): a union with static storage duration whose constructor makes no member active: its
// bytes are no object's value representation, zero as the storage was (MODEL.md 9.1's S81 [I] on constant initialization)
union V { int i; short s; constexpr V() { } };
V v;
int main() { return *static_cast<unsigned char*>(static_cast<void*>(&v)); }
