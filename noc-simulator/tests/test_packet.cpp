#include <gtest/gtest.h>
#include "Packet.h"

TEST(PacketTest, ConstructorSetsFields) {
    Packet pkt(42, 1, 2, 100);
    EXPECT_EQ(pkt.getId(), 42);
    EXPECT_EQ(pkt.getSourceId(), 1);
    EXPECT_EQ(pkt.getDestId(), 2);
    EXPECT_EQ(pkt.getGenerationTime(), 100);
    EXPECT_EQ(pkt.getStatus(), Packet::Status::GENERATED);
}

TEST(PacketTest, OriginalIdsPreservedAfterSwap) {
    Packet pkt(0, 10, 20, 0);
    EXPECT_EQ(pkt.getOriginalSourceId(), 10);
    EXPECT_EQ(pkt.getOriginalDestId(), 20);

    pkt.setSourceId(20);
    pkt.setDestId(10);

    EXPECT_EQ(pkt.getSourceId(), 20);
    EXPECT_EQ(pkt.getDestId(), 10);
    EXPECT_EQ(pkt.getOriginalSourceId(), 10);
    EXPECT_EQ(pkt.getOriginalDestId(), 20);
}

TEST(PacketTest, StatusTransitions) {
    Packet pkt(0, 1, 2, 0);
    EXPECT_EQ(pkt.getStatus(), Packet::Status::GENERATED);

    pkt.setStatus(Packet::Status::BUFFERED);
    EXPECT_EQ(pkt.getStatus(), Packet::Status::BUFFERED);

    pkt.setStatus(Packet::Status::IN_TRANSIT);
    EXPECT_EQ(pkt.getStatus(), Packet::Status::IN_TRANSIT);

    pkt.setStatus(Packet::Status::DELIVERED);
    EXPECT_EQ(pkt.getStatus(), Packet::Status::DELIVERED);
}

TEST(PacketTest, RTTFields) {
    Packet pkt(0, 1, 2, 0);
    EXPECT_FALSE(pkt.isReturnPacket());

    pkt.setReturnPacket(true);
    EXPECT_TRUE(pkt.isReturnPacket());

    pkt.setForwardArrivalTime(50);
    EXPECT_EQ(pkt.getForwardArrivalTime(), 50);
}

TEST(PacketTest, TimingFields) {
    Packet pkt(0, 1, 2, 10);
    pkt.setInjectionTime(15);
    EXPECT_EQ(pkt.getInjectionTime(), 15);

    pkt.setArrivalTime(25);
    EXPECT_EQ(pkt.getArrivalTime(), 25);
}

TEST(PacketTest, DefaultSizeAndType) {
    Packet pkt(0, 1, 2, 0);
    EXPECT_EQ(pkt.getSize(), 1);
    EXPECT_EQ(pkt.getType(), "Standard");
}
