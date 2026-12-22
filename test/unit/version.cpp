/******************************************************************************
 *                                                                            *
 * Copyright 2026 Jan Henrik Weinstock                                        *
 *                                                                            *
 * Licensed under the Apache License, Version 2.0 (the "License");            *
 * you may not use this file except in compliance with the License.           *
 * You may obtain a copy of the License at                                    *
 *                                                                            *
 *     http://www.apache.org/licenses/LICENSE-2.0                             *
 *                                                                            *
 * Unless required by applicable law or agreed to in writing, software        *
 * distributed under the License is distributed on an "AS IS" BASIS,          *
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.   *
 * See the License for the specific language governing permissions and        *
 * limitations under the License.                                             *
 *                                                                            *
 ******************************************************************************/

#include "testing.h"

using namespace testing;

TEST(version, defines) {
    EXPECT_GE(OR1KISS_VERSION_MAJOR, 2026);
    EXPECT_GE(OR1KISS_VERSION_MINOR, 1);
    EXPECT_LE(OR1KISS_VERSION_MINOR, 12);
    EXPECT_GE(OR1KISS_VERSION_PATCH, 1);
    EXPECT_LE(OR1KISS_VERSION_PATCH, 31);

    unsigned int version = OR1KISS_VERSION_MAJOR * 10000 +
                           OR1KISS_VERSION_MINOR * 100 + OR1KISS_VERSION_PATCH;
    EXPECT_EQ(OR1KISS_VERSION, version);

    EXPECT_THAT(OR1KISS_VERSION_STRING, StartsWith("or1kiss-"));
    EXPECT_FALSE(std::string(OR1KISS_GIT_REV).empty());
    EXPECT_FALSE(std::string(OR1KISS_GIT_REV_SHORT).empty());
}
