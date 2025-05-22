#define CATCH_CONFIG_MAIN  // This tells Catch to provide a main() - only do this once per test-runner!

#include "catch.hpp"
#include "PrimeChecker.hpp"

TEST_CASE("Test PrimeChecker 1.") {
    PrimeChecker pc;
    REQUIRE(pc.isPrime(5));
}

//test case mean to fail, this will give us the failing test case for A8
//A link to a pipeline in your GitLab project where a failing test case was identified in a branch other than the master branch
/*TEST_CASE("Failing test to trigger CI error") {
    PrimeChecker pc;
    REQUIRE(pc.isPrime(4)); 
}*/