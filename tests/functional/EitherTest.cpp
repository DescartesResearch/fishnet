#include <gtest/gtest.h>
#include <fishnet/Either.hpp>
#include <memory>
#include <string>

using fishnet::Either;

using Result = Either<int,std::string>;

static Result error(const std::string & message) {
    return Result(std::unexpected(message));
}

TEST(EitherTest, valueOrThrow) {
    Result value = 1;
    EXPECT_EQ(value.value_or_throw(), 1);
    try {
        error("error message").value_or_throw();
        FAIL() << "expected exception";
    } catch(const std::runtime_error & e) {
        EXPECT_STREQ(e.what(), "error message");
    }
    try {
        error("error message").value_or_throw("custom message");
        FAIL() << "expected exception";
    } catch(const std::runtime_error & e) {
        EXPECT_STREQ(e.what(), "custom message");
    }
}

TEST(EitherTest, valueOrThrowWithNonStringError) {
    Either<int,int> errorCode = std::unexpected(42);
    try {
        errorCode.value_or_throw();
        FAIL() << "expected exception";
    } catch(const std::runtime_error & e) {
        EXPECT_STREQ(e.what(), "No value present!");
    }
}

TEST(EitherTest, valueOrThrowMovesFromRvalue) {
    Either<std::unique_ptr<int>,std::string> value = std::make_unique<int>(1);
    std::unique_ptr<int> moved = std::move(value).value_or_throw();
    EXPECT_EQ(*moved, 1);
}

TEST(EitherTest, andThen) {
    auto half = [](int x) -> Result { return x % 2 == 0 ? Result(x / 2) : error("odd"); };
    Result even = 4;
    Result odd = 3;
    Result failed = error("failed");
    EXPECT_EQ(even.and_then(half).value_or_throw(), 2);
    EXPECT_EQ(odd.and_then(half).error(), "odd");
    EXPECT_EQ(failed.and_then(half).error(), "failed");
    EXPECT_EQ(Result(8).and_then(half).value_or_throw(), 4);
}

TEST(EitherTest, transform) {
    auto toString = [](int x){ return std::to_string(x); };
    Result value = 1;
    Result failed = error("failed");
    EXPECT_EQ(value.transform(toString).value_or_throw(), "1");
    EXPECT_EQ(failed.transform(toString).error(), "failed");
    EXPECT_EQ(Result(2).transform(toString).value_or_throw(), "2");
}

TEST(EitherTest, orElse) {
    Result value = 1;
    Result failed = error("failed");
    EXPECT_EQ(value.or_else([](){ return Result(2); }).value_or_throw(), 1);
    EXPECT_EQ(failed.or_else([](){ return Result(2); }).value_or_throw(), 2);
    EXPECT_EQ(error("failed").or_else([](){ return Result(3); }).value_or_throw(), 3);
}

TEST(EitherTest, ifValueOrError) {
    int valueCalls = 0;
    std::string errors;
    Result value = 1;
    Result failed = error("failed");
    value.if_value([&valueCalls](int){ valueCalls++; });
    failed.if_value([&valueCalls](int){ valueCalls++; });
    value.if_value_or_error([&valueCalls](int){ valueCalls++; }, [&errors](const std::string & e){ errors += e; });
    failed.if_value_or_error([&valueCalls](int){ valueCalls++; }, [&errors](const std::string & e){ errors += e; });
    EXPECT_EQ(valueCalls, 2);
    EXPECT_EQ(errors, "failed");
}

TEST(EitherTest, ifValueKeepsValue) {
    Either<std::string,std::string> value = std::string("value");
    value.if_value([](std::string){});
    EXPECT_EQ(value.value_or_throw(), "value");
    Either<std::string,std::string> failed = std::unexpected(std::string("failed"));
    failed.if_value_or_error([](std::string){}, [](std::string){});
    EXPECT_EQ(failed.error(), "failed");
}
