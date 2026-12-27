# Catch2 pass counts (task 2.2)

Compared with the Boost.Test counts on the same tree, before the port. The
Boost counts come from `--report_level=detailed` on the same binaries.

| Binary | Boost.Test (cases / assertions) | Catch2 v3.16.1 (cases / assertions) | Result |
|---|---|---|---|
| `test-eterm` | 73 / 1775 | 73 / 1775 | Match |
| `test-connect` | 3 / 1500022 | 3 / 1500022 | Match |
| `test-lockfree` | 2 / 33005 | 2 / 33005 | Match |

All three exit 0 in the GCC 14 container. `ctest -R test-eixx` passes.

Note on the earlier 1.2 baseline (`baseline.md`): it recorded 67 cases for
`test-eterm` and an abort in `test_async_queue`. The count grew because the
transport and mailbox tests were added. The abort was the `bad_weak_ptr` from
`boost::enable_shared_from_this` with `std::shared_ptr`; it is fixed by
group 3 (`std::enable_shared_from_this`), so `test-connect` passes.

Conversion: the port is mechanical. `BOOST_AUTO_TEST_CASE` became
`TEST_CASE`, `BOOST_CHECK_EQUAL(a, b)` became `CHECK((a) == (b))`, and the
other macros map one to one. Two literal-first comparisons were reordered so
the atom is on the left (`atom::operator==` takes `const char*`, and Catch2
needs the left operand to be the class type). `ctest` now runs `test-eterm`
without arguments; the Boost `-l message` option is not valid for Catch2.
