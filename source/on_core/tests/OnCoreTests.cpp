#include "on/core/Clock.hpp"
#include "on/core/Id.hpp"
#include "on/core/Log.hpp"
#include "on/core/Math.hpp"
#include "on/core/Memory.hpp"
#include "on/core/ResourceId.hpp"
#include "on/core/Time.hpp"
#include <catch2/catch_test_macros.hpp>
#include <atomic>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <thread>
#include <unordered_set>
#include <vector>
namespace { struct EntityTag {}; using EntityId=on::core::Id<EntityTag>; }
TEST_CASE("Strong IDs reserve zero, remain type-safe, and support hashing") {
    const EntityId invalid; const EntityId valid{42};
    REQUIRE_FALSE(invalid.isValid()); REQUIRE_FALSE(static_cast<bool>(invalid));
    REQUIRE(valid.isValid()); REQUIRE(valid.value()==42); REQUIRE(EntityId{42}==valid);
    const std::unordered_set<EntityId> ids{invalid,valid};
    REQUIRE(ids.contains(EntityId{42}));
    REQUIRE(ids.size()==2);
}
TEST_CASE("ResourceId supports canonical round-trip parsing and preserves output on failure") {
    const auto id=on::core::ResourceId::parse("00112233-4455-6677-8899-aabbccddeeff");
    REQUIRE(id.toString()=="00112233-4455-6677-8899-aabbccddeeff");
    on::core::ResourceId parsed;
    REQUIRE(on::core::ResourceId::tryParse(id.toString(),parsed)); REQUIRE(parsed==id);
    const auto sentinel=on::core::ResourceId::parse("ffeeddcc-bbaa-9988-7766-554433221100");
    parsed=sentinel;
    REQUIRE_FALSE(on::core::ResourceId::tryParse("not-a-resource-id",parsed));
    REQUIRE(parsed==sentinel);
    REQUIRE_THROWS_AS(on::core::ResourceId::parse("not-a-resource-id"),std::invalid_argument);
}
TEST_CASE("Random ResourceIds are non-null and UUID v4 shaped") {
    const auto first=on::core::ResourceId::random(); const auto second=on::core::ResourceId::random();
    REQUIRE_FALSE(first.isNull()); REQUIRE(first!=second);
    REQUIRE((first.bytes()[6]&0xF0U)==0x40U); REQUIRE((first.bytes()[8]&0xC0U)==0x80U);
}
TEST_CASE("Duration preserves nanosecond precision, truncates fractions toward zero, and checks overflow") {
    const auto d=on::core::Duration::fromSeconds(1.25);
    REQUIRE(d.nanoseconds()==1'250'000'000); REQUIRE(d.seconds()==1.25);
    REQUIRE(on::core::Duration::fromSeconds(1.9e-9).nanoseconds()==1);
    REQUIRE(on::core::Duration::fromSeconds(-1.9e-9).nanoseconds()==-1);
    REQUIRE((d+on::core::Duration::fromNanoseconds(1)).nanoseconds()==1'250'000'001);
    REQUIRE_THROWS_AS(on::core::Duration::fromSeconds(INFINITY),std::invalid_argument);
    REQUIRE_THROWS_AS(on::core::Duration::fromSeconds(static_cast<double>(std::numeric_limits<std::int64_t>::max())/1.0e9*2.0),std::out_of_range);
    REQUIRE_THROWS_AS(on::core::Duration::fromNanoseconds(std::numeric_limits<std::int64_t>::max())+
                      on::core::Duration::fromNanoseconds(1),std::overflow_error);
    REQUIRE_THROWS_AS(on::core::Duration::fromNanoseconds(std::numeric_limits<std::int64_t>::min())-
                      on::core::Duration::fromNanoseconds(1),std::overflow_error);
}
TEST_CASE("TimePoint arithmetic checks positive and negative overflow") {
    const on::core::TimePoint latest{std::numeric_limits<std::int64_t>::max()};
    const on::core::TimePoint earliest{std::numeric_limits<std::int64_t>::min()};
    REQUIRE_THROWS_AS(latest+on::core::Duration::fromNanoseconds(1),std::overflow_error);
    REQUIRE_THROWS_AS(earliest-on::core::Duration::fromNanoseconds(1),std::overflow_error);
    REQUIRE_THROWS_AS(latest-earliest,std::overflow_error);
}
TEST_CASE("Clock and Stopwatch are monotonic") {
    const auto before=on::core::Clock::now(); on::core::Stopwatch stopwatch;
    const auto after=on::core::Clock::now();
    REQUIRE(after>=before); REQUIRE(stopwatch.elapsed().nanoseconds()>=0);
    stopwatch.reset(); REQUIRE(stopwatch.elapsed().nanoseconds()>=0);
}
TEST_CASE("Logger applies level filter and invokes configured sink") {
    auto& logger=on::core::Logger::instance(); std::vector<on::core::LogRecord> records;
    const auto previous=logger.minimumLevel();
    logger.setSink([&records](const auto& record){ records.push_back(record); });
    logger.setMinimumLevel(on::core::LogLevel::Warning);
    logger.write(on::core::LogLevel::Info,"test","filtered");
    logger.write(on::core::LogLevel::Warning,"test","visible");
    REQUIRE(records.size()==1); REQUIRE(records.front().category=="test");
    REQUIRE(records.front().message=="visible");

    logger.setMinimumLevel(on::core::LogLevel::Trace);
    logger.write(on::core::LogLevel::Off,"test","must not be emitted");
    REQUIRE(records.size()==1);
    logger.setMinimumLevel(on::core::LogLevel::Off);
    logger.write(on::core::LogLevel::Critical,"test","disabled");
    REQUIRE(records.size()==1);

    logger.setMinimumLevel(previous); logger.setSink({});
}
TEST_CASE("Logger may invoke a configured sink concurrently") {
    auto& logger=on::core::Logger::instance();
    const auto previous=logger.minimumLevel();
    std::atomic<std::size_t> calls{0};
    logger.setSink([&calls](const auto&){ calls.fetch_add(1,std::memory_order_relaxed); });
    logger.setMinimumLevel(on::core::LogLevel::Trace);
    constexpr int threadCount=4;
    constexpr int writesPerThread=250;
    std::vector<std::thread> workers;
    workers.reserve(threadCount);
    for(int i=0;i<threadCount;++i) {
        workers.emplace_back([&logger] {
            for(int j=0;j<writesPerThread;++j)
                logger.write(on::core::LogLevel::Info,"concurrency","record");
        });
    }
    for(auto& worker:workers) worker.join();
    REQUIRE(calls.load(std::memory_order_relaxed)==static_cast<std::size_t>(threadCount*writesPerThread));
    logger.setMinimumLevel(previous); logger.setSink({});
}
TEST_CASE("GLM mapping uses explicit quaternion component order") {
    const on::core::math::QuaternionXYZW data{1.0F,2.0F,3.0F,4.0F};
    const auto q=on::core::math::fromXYZW(data);
    REQUIRE(q.w==4.0F); REQUIRE(q.x==1.0F); REQUIRE(q.y==2.0F); REQUIRE(q.z==3.0F);
    const auto roundTrip=on::core::math::toXYZW(q);
    REQUIRE(roundTrip.x==data.x); REQUIRE(roundTrip.y==data.y);
    REQUIRE(roundTrip.z==data.z); REQUIRE(roundTrip.w==data.w);
}
TEST_CASE("Memory facade exposes standard PMR default resource") {
    REQUIRE(on::core::defaultMemoryResource()==std::pmr::get_default_resource());
}
