#include <gtest/gtest.h>
#include <fishnet/CompositePredicate.hpp>

using namespace fishnet::util;

struct CopyCounter {
    static inline size_t copies = 0;
    int value;
    CopyCounter(int value):value(value){}
    CopyCounter(const CopyCounter & other):value(other.value){ copies++; }
    CopyCounter & operator=(const CopyCounter & other){ value = other.value; copies++; return *this; }
};

TEST(CompositePredicateTest, allOf) {
    AllOfPredicate<int> predicate;
    EXPECT_TRUE(predicate(1));
    predicate.add([](int x){ return x > 0; });
    predicate.add([](int x){ return x < 10; });
    EXPECT_TRUE(predicate(5));
    EXPECT_FALSE(predicate(-1));
    EXPECT_FALSE(predicate(10));
}

TEST(CompositePredicateTest, anyOf) {
    AnyOfPredicate<int> predicate;
    EXPECT_FALSE(predicate(1));
    predicate.add([](int x){ return x < 0; });
    predicate.add([](int x){ return x > 10; });
    EXPECT_TRUE(predicate(-1));
    EXPECT_TRUE(predicate(11));
    EXPECT_FALSE(predicate(5));
}

TEST(CompositePredicateTest, constructFromLambda) {
    auto allOf = AllOfPredicate<int,int>([](int lhs, int rhs){ return lhs < rhs; });
    EXPECT_TRUE(allOf(1,2));
    EXPECT_FALSE(allOf(2,1));
    auto anyOf = AnyOfPredicate<int>([](int x){ return x == 0; });
    EXPECT_TRUE(anyOf(0));
    EXPECT_FALSE(anyOf(1));
}

TEST(CompositePredicateTest, argumentsAreNotCopied) {
    AllOfPredicate<CopyCounter,CopyCounter> allOf;
    allOf.add([](const CopyCounter & lhs, const CopyCounter & rhs){ return lhs.value < rhs.value; });
    allOf.add([](const CopyCounter & lhs, const CopyCounter & rhs){ return lhs.value != rhs.value; });
    AnyOfPredicate<CopyCounter,CopyCounter> anyOf;
    anyOf.add([](const CopyCounter & lhs, const CopyCounter & rhs){ return lhs.value > rhs.value; });
    anyOf.add([](const CopyCounter & lhs, const CopyCounter & rhs){ return lhs.value < rhs.value; });
    CopyCounter lhs{1};
    CopyCounter rhs{2};
    CopyCounter::copies = 0;
    EXPECT_TRUE(allOf(lhs,rhs));
    EXPECT_TRUE(anyOf(lhs,rhs));
    EXPECT_EQ(CopyCounter::copies,0);
}
