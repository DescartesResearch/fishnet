#include <gtest/gtest.h>
#include <fishnet/Option.hpp>
#include <memory>
#include <string>

using fishnet::Option;

TEST(OptionTest, valueOrThrow) {
    Option<int> value = 1;
    EXPECT_EQ(value.value_or_throw(), 1);
    Option<int> empty;
    EXPECT_THROW(empty.value_or_throw(), std::runtime_error);
    try {
        empty.value_or_throw("custom message");
        FAIL() << "expected exception";
    } catch(const std::runtime_error & error) {
        EXPECT_STREQ(error.what(), "custom message");
    }
}

TEST(OptionTest, valueOrThrowMovesFromRvalue) {
    Option<std::unique_ptr<int>> value = std::make_unique<int>(1);
    std::unique_ptr<int> moved = std::move(value).value_or_throw();
    EXPECT_EQ(*moved, 1);
}

TEST(OptionTest, andThen) {
    auto half = [](int x) -> Option<int> { return x % 2 == 0 ? Option<int>(x / 2) : Option<int>(); };
    Option<int> even = 4;
    Option<int> odd = 3;
    Option<int> empty;
    EXPECT_EQ(even.and_then(half).value_or_throw(), 2);
    EXPECT_FALSE(odd.and_then(half).has_value());
    EXPECT_FALSE(empty.and_then(half).has_value());
    EXPECT_EQ(Option<int>(8).and_then(half).value_or_throw(), 4);
}

TEST(OptionTest, transform) {
    auto toString = [](int x){ return std::to_string(x); };
    Option<int> value = 1;
    Option<int> empty;
    EXPECT_EQ(value.transform(toString).value_or_throw(), "1");
    EXPECT_FALSE(empty.transform(toString).has_value());
    EXPECT_EQ(Option<int>(2).transform(toString).value_or_throw(), "2");
}

TEST(OptionTest, orElse) {
    Option<int> value = 1;
    Option<int> empty;
    EXPECT_EQ(value.or_else([](){ return 2; }).value_or_throw(), 1);
    EXPECT_EQ(empty.or_else([](){ return 2; }).value_or_throw(), 2);
    EXPECT_EQ(Option<int>().or_else([](){ return Option<int>(3); }).value_or_throw(), 3);
}

TEST(OptionTest, filter) {
    auto positive = [](int x){ return x > 0; };
    Option<int> value = 1;
    Option<int> negative = -1;
    Option<int> empty;
    EXPECT_TRUE(value.filter(positive).has_value());
    EXPECT_FALSE(negative.filter(positive).has_value());
    EXPECT_FALSE(empty.filter(positive).has_value());
}

TEST(OptionTest, ifValue) {
    int calls = 0;
    Option<int> value = 1;
    Option<int> empty;
    value.if_value([&calls](int x){ calls += x; });
    empty.if_value([&calls](int){ calls += 10; });
    EXPECT_EQ(calls, 1);
}

TEST(OptionTest, ifValueOrElse) {
    int valueCalls = 0;
    int elseCalls = 0;
    Option<int> value = 1;
    Option<int> empty;
    value.if_value_or_else([&valueCalls](int){ valueCalls++; }, [&elseCalls](){ elseCalls++; });
    empty.if_value_or_else([&valueCalls](int){ valueCalls++; }, [&elseCalls](){ elseCalls++; });
    EXPECT_EQ(valueCalls, 1);
    EXPECT_EQ(elseCalls, 1);
}

TEST(OptionTest, ifValueKeepsValue) {
    Option<std::string> value = std::string("value");
    value.if_value([](std::string){});
    EXPECT_EQ(value.value_or_throw(), "value");
    value.if_value_or_else([](std::string){}, [](){});
    EXPECT_EQ(value.value_or_throw(), "value");
}
