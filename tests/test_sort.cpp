#include <array.hpp>
#include "sort.hpp"

#include <cppunit/extensions/HelperMacros.h>

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <functional>
#include <numeric>
#include <random>
#include <string>
#include <vector>

namespace sort_tests {

struct Tracked {
    static int alive;
    static int copies;
    static int copyAssignments;
    static int moves;

    int value;

    explicit Tracked(int value) : value(value) {
        ++alive;
    }

    Tracked(const Tracked& other) : value(other.value) {
        ++alive;
        ++copies;
    }

    Tracked(Tracked&& other) noexcept : value(other.value) {
        ++alive;
        ++moves;
        other.value = -1;
    }

    Tracked& operator=(const Tracked& other) {
        value = other.value;
        ++copyAssignments;
        return *this;
    }

    Tracked& operator=(Tracked&& other) noexcept {
        value = other.value;
        ++moves;
        other.value = -1;
        return *this;
    }

    ~Tracked() {
        --alive;
    }

    static void reset() {
        alive = 0;
        copies = 0;
        copyAssignments = 0;
        moves = 0;
    }

    static void resetCounters() {
        copies = 0;
        copyAssignments = 0;
        moves = 0;
    }
};

int Tracked::alive = 0;
int Tracked::copies = 0;
int Tracked::copyAssignments = 0;
int Tracked::moves = 0;

struct Record {
    int key;
    std::string name;
};

bool lessInt(const int& lhs, const int& rhs) {
    return lhs < rhs;
}

template <typename T, typename Compare>
bool isSorted(const std::vector<T>& values, Compare comp) {
    for (std::size_t i = 1; i < values.size(); ++i) {
        if (comp(values[i], values[i - 1])) {
            return false;
        }
    }
    return true;
}

template <typename T, typename Compare>
void sortRange(std::vector<T>& values, Compare comp) {
    if (values.empty()) {
        return;
    }
    sort(values.data(), values.data() + values.size(), comp);
}

template <typename T, typename Compare>
bool sameMultiset(std::vector<T> lhs, std::vector<T> rhs, Compare comp) {
    std::sort(lhs.begin(), lhs.end(), comp);
    std::sort(rhs.begin(), rhs.end(), comp);
    return lhs == rhs;
}

std::vector<int> shuffledValues(int size, unsigned int seed) {
    std::vector<int> values(static_cast<std::size_t>(size));
    std::iota(values.begin(), values.end(), 0);
    std::shuffle(values.begin(), values.end(), std::mt19937(seed));
    return values;
}

std::vector<int> randomValues(int size, unsigned int seed, int minimum, int maximum) {
    std::mt19937 generator(seed);
    std::uniform_int_distribution<int> distribution(minimum, maximum);

    std::vector<int> values(static_cast<std::size_t>(size));
    for (int& value : values) {
        value = distribution(generator);
    }
    return values;
}

class SortTest : public CppUnit::TestFixture {
    CPPUNIT_TEST_SUITE(SortTest);
    CPPUNIT_TEST(testEmptyRange);
    CPPUNIT_TEST(testSingleElement);
    CPPUNIT_TEST(testTwoElements);
    CPPUNIT_TEST(testTaskExample);
    CPPUNIT_TEST(testSmallFixedArrays);
    CPPUNIT_TEST(testAllSizesAroundThreshold);
    CPPUNIT_TEST(testRandomSmallArrays);
    CPPUNIT_TEST(testRandomLargeArrays);
    CPPUNIT_TEST(testAlreadySortedLarge);
    CPPUNIT_TEST(testReverseSortedLarge);
    CPPUNIT_TEST(testOrganPipeLarge);
    CPPUNIT_TEST(testManyDuplicates);
    CPPUNIT_TEST(testAllEqualLarge);
    CPPUNIT_TEST(testDescendingComparator);
    CPPUNIT_TEST(testFunctionPointerComparator);
    CPPUNIT_TEST(testFunctionObjectComparator);
    CPPUNIT_TEST(testAbsoluteValueComparator);
    CPPUNIT_TEST(testStrings);
    CPPUNIT_TEST(testStringsByLength);
    CPPUNIT_TEST(testNonTrivialRecords);
    CPPUNIT_TEST(testDoubleValues);
    CPPUNIT_TEST(testMoveSemantics);
    CPPUNIT_TEST(testMoveSemanticsSmall);
    CPPUNIT_TEST(testSubrange);
    CPPUNIT_TEST(testArraySort);
    CPPUNIT_TEST(testArrayStrings);
    CPPUNIT_TEST(testArrayMoveSemantics);
    CPPUNIT_TEST(testArrayEmpty);
    CPPUNIT_TEST_SUITE_END();

public:
    void setUp() override {
        Tracked::reset();
    }

    void testEmptyRange() {
        sort(static_cast<int*>(nullptr), static_cast<int*>(nullptr), lessInt);

        int value = 42;
        sort(&value, &value, lessInt);
        CPPUNIT_ASSERT_EQUAL(42, value);

        std::vector<int> values = {3, 1, 2};
        sort(values.data(), values.data(), lessInt);
        CPPUNIT_ASSERT_EQUAL(3, values[0]);
        CPPUNIT_ASSERT_EQUAL(1, values[1]);
        CPPUNIT_ASSERT_EQUAL(2, values[2]);
    }

    void testSingleElement() {
        std::vector<int> values = {7};
        sortRange(values, lessInt);

        CPPUNIT_ASSERT(values.size() == 1);
        CPPUNIT_ASSERT_EQUAL(7, values[0]);
    }

    void testTwoElements() {
        std::vector<int> ascending = {1, 2};
        sortRange(ascending, lessInt);
        CPPUNIT_ASSERT(ascending == std::vector<int>({1, 2}));

        std::vector<int> descending = {2, 1};
        sortRange(descending, lessInt);
        CPPUNIT_ASSERT(descending == std::vector<int>({1, 2}));

        std::vector<int> equal = {5, 5};
        sortRange(equal, lessInt);
        CPPUNIT_ASSERT(equal == std::vector<int>({5, 5}));
    }

    void testTaskExample() {
        int values[100];
        for (int i = 0; i < 100; ++i) {
            values[i] = (i * 37) % 100;
        }

        sort(values, values + 100, [](int left, int right) { return left < right; });

        for (int i = 0; i < 100; ++i) {
            CPPUNIT_ASSERT_EQUAL(i, values[i]);
        }
    }

    void testSmallFixedArrays() {
        const std::vector<std::vector<int>> inputs = {
            {3, 1, 2},
            {2, 1, 3},
            {3, 2, 1},
            {1, 3, 2},
            {2, 3, 1},
            {1, 2, 3},
            {5, 5, 4, 4, 3, 3},
            {1, 1, 1, 1},
            {9, 1, 8, 2, 7, 3},
            {0, -1, 0, -1, 0, -1},
        };

        for (const std::vector<int>& input : inputs) {
            std::vector<int> expected = input;
            std::sort(expected.begin(), expected.end());

            std::vector<int> values = input;
            sortRange(values, lessInt);

            CPPUNIT_ASSERT(values == expected);
        }
    }

    void testAllSizesAroundThreshold() {
        for (int size = 0; size <= 64; ++size) {
            std::vector<int> ascending(static_cast<std::size_t>(size));
            std::iota(ascending.begin(), ascending.end(), 0);

            std::vector<int> descending = ascending;
            std::reverse(descending.begin(), descending.end());

            std::vector<int> equal(static_cast<std::size_t>(size), 42);

            std::vector<int> duplicates(static_cast<std::size_t>(size));
            for (int i = 0; i < size; ++i) {
                duplicates[static_cast<std::size_t>(i)] = i % 7;
            }

            std::vector<int> random = randomValues(size, static_cast<unsigned int>(size + 1), -50, 50);

            const std::vector<std::vector<int>*> patterns = {
                &ascending,
                &descending,
                &equal,
                &duplicates,
                &random,
            };

            for (const std::vector<int>* pattern : patterns) {
                std::vector<int> expected = *pattern;
                std::sort(expected.begin(), expected.end());

                std::vector<int> values = *pattern;
                if (!values.empty()) {
                    sortRange(values, lessInt);
                }

                CPPUNIT_ASSERT(values == expected);
            }
        }
    }

    void testRandomSmallArrays() {
        for (int size = 0; size <= 80; ++size) {
            for (unsigned int seed = 0; seed < 10; ++seed) {
                std::vector<int> values = randomValues(size, seed * 131 + 7, -1000, 1000);
                std::vector<int> expected = values;
                std::sort(expected.begin(), expected.end());

                sortRange(values, lessInt);

                CPPUNIT_ASSERT(values == expected);
            }
        }
    }

    void testRandomLargeArrays() {
        const int sizes[] = {257, 1000, 4096, 10000};

        for (int size : sizes) {
            std::vector<int> values = randomValues(size, static_cast<unsigned int>(size), -100000, 100000);
            std::vector<int> expected = values;
            std::sort(expected.begin(), expected.end());

            sortRange(values, lessInt);

            CPPUNIT_ASSERT(values == expected);
        }
    }

    void testAlreadySortedLarge() {
        const int size = 20000;
        std::vector<int> values(static_cast<std::size_t>(size));
        std::iota(values.begin(), values.end(), 0);

        sortRange(values, lessInt);

        for (int i = 0; i < size; ++i) {
            CPPUNIT_ASSERT_EQUAL(i, values[static_cast<std::size_t>(i)]);
        }
    }

    void testReverseSortedLarge() {
        const int size = 20000;
        std::vector<int> values(static_cast<std::size_t>(size));
        for (int i = 0; i < size; ++i) {
            values[static_cast<std::size_t>(i)] = size - i - 1;
        }

        sortRange(values, lessInt);

        for (int i = 0; i < size; ++i) {
            CPPUNIT_ASSERT_EQUAL(i, values[static_cast<std::size_t>(i)]);
        }
    }

    void testOrganPipeLarge() {
        const int half = 10000;
        std::vector<int> values;
        values.reserve(static_cast<std::size_t>(half * 2));

        for (int i = 0; i <= half; ++i) {
            values.push_back(i);
        }
        for (int i = half - 1; i >= 0; --i) {
            values.push_back(i);
        }

        sortRange(values, lessInt);

        CPPUNIT_ASSERT(isSorted(values, lessInt));

        std::size_t index = 0;
        for (int value = 0; value <= half; ++value) {
            CPPUNIT_ASSERT_EQUAL(value, values[index++]);
            if (value != half) {
                CPPUNIT_ASSERT_EQUAL(value, values[index++]);
            }
        }
    }

    void testManyDuplicates() {
        std::vector<int> values = randomValues(20000, 12345, 0, 9);
        std::vector<int> expected = values;
        std::sort(expected.begin(), expected.end());

        sortRange(values, lessInt);

        CPPUNIT_ASSERT(values == expected);
    }

    void testAllEqualLarge() {
        std::vector<int> values(20000, 7);

        sortRange(values, lessInt);

        for (int value : values) {
            CPPUNIT_ASSERT_EQUAL(7, value);
        }
    }

    void testDescendingComparator() {
        std::vector<int> values = shuffledValues(1000, 42);
        sortRange(values, [](int left, int right) { return left > right; });

        for (int i = 0; i < 1000; ++i) {
            CPPUNIT_ASSERT_EQUAL(999 - i, values[static_cast<std::size_t>(i)]);
        }
    }

    void testFunctionPointerComparator() {
        std::vector<int> values = randomValues(1000, 7, -500, 500);
        std::vector<int> expected = values;
        std::sort(expected.begin(), expected.end());

        sortRange(values, lessInt);

        CPPUNIT_ASSERT(values == expected);
    }

    void testFunctionObjectComparator() {
        std::vector<int> values = shuffledValues(500, 13);
        sortRange(values, std::greater<int>());

        for (int i = 0; i < 500; ++i) {
            CPPUNIT_ASSERT_EQUAL(499 - i, values[static_cast<std::size_t>(i)]);
        }
    }

    void testAbsoluteValueComparator() {
        std::vector<int> values = {-5, 3, -1, 0, 2, -2, 4, -4, 1, 5, 0, -3};
        const std::vector<int> original = values;

        auto comp = [](int left, int right) { return std::abs(left) < std::abs(right); };
        sortRange(values, comp);

        CPPUNIT_ASSERT(isSorted(values, comp));

        std::vector<int> sortedValues = values;
        std::vector<int> sortedOriginal = original;
        std::sort(sortedValues.begin(), sortedValues.end());
        std::sort(sortedOriginal.begin(), sortedOriginal.end());
        CPPUNIT_ASSERT(sortedValues == sortedOriginal);

        for (std::size_t i = 1; i < values.size(); ++i) {
            CPPUNIT_ASSERT(std::abs(values[i - 1]) <= std::abs(values[i]));
        }
    }

    void testStrings() {
        std::vector<std::string> values = {
            "pear",
            "apple",
            "",
            "banana",
            "apple",
            "cherry",
            "date",
            "",
            "fig",
        };
        std::vector<std::string> expected = values;
        std::sort(expected.begin(), expected.end());

        sortRange(values, [](const std::string& left, const std::string& right) { return left < right; });

        CPPUNIT_ASSERT(values == expected);
    }

    void testStringsByLength() {
        std::vector<std::string> values = {
            "bbb",
            "a",
            "cc",
            "dd",
            "b",
            "aaa",
            "c",
            "",
            "ee",
        };
        const std::vector<std::string> original = values;

        auto comp = [](const std::string& left, const std::string& right) {
            if (left.size() != right.size()) {
                return left.size() < right.size();
            }
            return left < right;
        };

        sortRange(values, comp);

        CPPUNIT_ASSERT(isSorted(values, comp));
        CPPUNIT_ASSERT(sameMultiset(values, original, comp));
    }

    void testNonTrivialRecords() {
        const char* names[] = {"gamma", "alpha", "beta", "delta", "alpha"};

        std::vector<Record> values;
        for (int i = 0; i < 100; ++i) {
            values.push_back(Record{i % 10, names[i % 5]});
        }

        auto comp = [](const Record& left, const Record& right) {
            if (left.name != right.name) {
                return left.name < right.name;
            }
            return left.key > right.key;
        };

        std::vector<Record> expected = values;
        std::sort(expected.begin(), expected.end(), comp);

        sort(values.data(), values.data() + values.size(), comp);

        CPPUNIT_ASSERT(values.size() == expected.size());
        for (std::size_t i = 0; i < values.size(); ++i) {
            CPPUNIT_ASSERT_EQUAL(expected[i].key, values[i].key);
            CPPUNIT_ASSERT_EQUAL(expected[i].name, values[i].name);
        }
    }

    void testDoubleValues() {
        std::vector<double> values = {
            3.5,
            -2.25,
            0.0,
            -0.0,
            1e-9,
            1e9,
            3.5,
            -2.25,
            42.0,
            -1e9,
        };
        std::vector<double> expected = values;
        std::sort(expected.begin(), expected.end());

        sortRange(values, [](double left, double right) { return left < right; });

        CPPUNIT_ASSERT(values == expected);
    }

    void testMoveSemantics() {
        const int count = 1000;
        {
            std::vector<Tracked> values;
            values.reserve(static_cast<std::size_t>(count));

            for (int i = 0; i < count; ++i) {
                values.emplace_back((i * 37) % count);
            }

            Tracked::resetCounters();

            auto comp = [](const Tracked& left, const Tracked& right) {
                return left.value < right.value;
            };

            sort(values.data(), values.data() + values.size(), comp);

            // median_() copies the pivot once per partition; element movement
            // itself must use moves, never copy assignment.
            CPPUNIT_ASSERT_EQUAL(0, Tracked::copyAssignments);
            CPPUNIT_ASSERT(Tracked::moves > Tracked::copies);
            CPPUNIT_ASSERT_EQUAL(count, Tracked::alive);
            CPPUNIT_ASSERT(isSorted(values, comp));

            for (int i = 0; i < count; ++i) {
                CPPUNIT_ASSERT_EQUAL(i, values[static_cast<std::size_t>(i)].value);
            }
        }

        CPPUNIT_ASSERT_EQUAL(0, Tracked::alive);
    }

    void testMoveSemanticsSmall() {
        {
            std::vector<Tracked> values;
            values.emplace_back(5);
            values.emplace_back(1);
            values.emplace_back(4);
            values.emplace_back(2);
            values.emplace_back(3);

            Tracked::resetCounters();

            auto comp = [](const Tracked& left, const Tracked& right) {
                return left.value < right.value;
            };

            sort(values.data(), values.data() + values.size(), comp);

            CPPUNIT_ASSERT_EQUAL(0, Tracked::copies);
            CPPUNIT_ASSERT(Tracked::moves > 0);
            CPPUNIT_ASSERT_EQUAL(5, Tracked::alive);

            for (int i = 0; i < 5; ++i) {
                CPPUNIT_ASSERT_EQUAL(i + 1, values[static_cast<std::size_t>(i)].value);
            }
        }

        CPPUNIT_ASSERT_EQUAL(0, Tracked::alive);
    }

    void testSubrange() {
        std::vector<int> values = {5, 9, 4, 3, 8, 1, 7};
        const std::vector<int> expected = {5, 3, 4, 8, 9, 1, 7};

        sort(values.data() + 1, values.data() + 5, lessInt);

        CPPUNIT_ASSERT(values == expected);
    }

    void testArraySort() {
        Array<int> array;
        for (int i = 0; i < 100; ++i) {
            array.insert((i * 53) % 100);
        }

        sort(&array[0], &array[0] + array.size(), lessInt);

        CPPUNIT_ASSERT_EQUAL(100, array.size());
        for (int i = 0; i < array.size(); ++i) {
            CPPUNIT_ASSERT_EQUAL(i, array[i]);
        }

        const Array<int>& constArray = array;
        CPPUNIT_ASSERT_EQUAL(0, constArray[0]);
        CPPUNIT_ASSERT_EQUAL(99, constArray[99]);
    }

    void testArrayStrings() {
        const char* words[] = {"pear", "apple", "banana", "apple", "cherry", "", "date"};
        const std::size_t count = sizeof(words) / sizeof(words[0]);

        Array<std::string> array;
        std::vector<std::string> expected;
        for (std::size_t i = 0; i < count; ++i) {
            array.insert(std::string(words[i]));
            expected.push_back(std::string(words[i]));
        }
        std::sort(expected.begin(), expected.end());

        sort(&array[0], &array[0] + array.size(),
             [](const std::string& left, const std::string& right) { return left < right; });

        CPPUNIT_ASSERT_EQUAL(static_cast<int>(count), array.size());
        for (std::size_t i = 0; i < count; ++i) {
            CPPUNIT_ASSERT_EQUAL(expected[i], array[static_cast<int>(i)]);
        }
    }

    void testArrayMoveSemantics() {
        const int count = 200;
        {
            Array<Tracked> array;
            for (int i = 0; i < count; ++i) {
                array.insert(Tracked((i * 17) % count));
            }

            Tracked::resetCounters();

            auto comp = [](const Tracked& left, const Tracked& right) {
                return left.value < right.value;
            };

            sort(&array[0], &array[0] + array.size(), comp);

            // median_() copies the pivot once per partition; element movement
            // itself must use moves, never copy assignment.
            CPPUNIT_ASSERT_EQUAL(0, Tracked::copyAssignments);
            CPPUNIT_ASSERT(Tracked::moves > Tracked::copies);
            CPPUNIT_ASSERT_EQUAL(count, Tracked::alive);

            for (int i = 0; i < count; ++i) {
                CPPUNIT_ASSERT_EQUAL(i, array[i].value);
            }
        }

        CPPUNIT_ASSERT_EQUAL(0, Tracked::alive);
    }

    void testArrayEmpty() {
        Array<int> array;

        if (array.size() > 0) {
            sort(&array[0], &array[0] + array.size(), lessInt);
        }

        CPPUNIT_ASSERT_EQUAL(0, array.size());
    }
};

} // namespace sort_tests

CPPUNIT_TEST_SUITE_REGISTRATION(sort_tests::SortTest);
