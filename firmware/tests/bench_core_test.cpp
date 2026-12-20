#include "BenchCore.hpp"
#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <map>
#include <vector>

using namespace axl::bench;
static unsigned checks = 0;
static void expect(bool result, const char* label) {
    ++checks;
    if (!result) { std::cerr << "FAIL: " << label << '\n'; std::exit(EXIT_FAILURE); }
}
static bool near(double a, double b, double tolerance = 0.01) { return std::abs(a-b) < tolerance; }
struct FakeBus : RegisterBus {
    std::map<std::uint8_t, std::array<std::uint8_t, 256>> devices;
    struct Write { std::uint8_t addr, reg, value; };
    std::vector<Write> writes;
    bool failRead = false, failWrite = false, ignoreWrite = false;
    bool probe(std::uint8_t address) override { return devices.count(address) == 1; }
    bool write(std::uint8_t address, std::uint8_t reg, std::uint8_t value) override {
        if (failWrite || !probe(address)) return false;
        writes.push_back({address,reg,value});
        if (ignoreWrite) return true;
        devices[address][reg] = value;
        if (address == pcaAddress && reg == pcaAllOffHigh && value == pcaFullOff) {
            for (std::size_t i = 0; i < pcaChannels; ++i) devices[address][pcaFirstOffHigh + i*4] = pcaFullOff;
        }
        return true;
    }
    bool read(std::uint8_t address, std::uint8_t reg, std::uint8_t* data, std::size_t length) override {
        if (failRead || !probe(address) || static_cast<std::size_t>(reg)+length>256) return false;
        for (std::size_t i=0; i<length; ++i) data[i] = devices[address][reg+i];
        return true;
    }
};
static void putWord(std::array<std::uint8_t,256>& reg, std::size_t i, std::int16_t value) {
    const auto bits=static_cast<std::uint16_t>(value);
    reg[i]=static_cast<std::uint8_t>(bits>>8); reg[i+1]=static_cast<std::uint8_t>(bits&0xFF);
}
int main() {
    FakeBus bus;
    PcaDiagnostics pca(bus);
    expect(!pca.probe() && !pca.forceAllOff(), "missing PCA is not success");
    expect(bus.writes.empty(), "missing PCA receives no writes");
    bus.devices[pcaAddress] = {};
    expect(pca.probe() && !pca.verifyAllOff(), "ACK does not prove outputs off");
    expect(bus.writes.empty(), "probe and check are read only");
    bus.ignoreWrite = true;
    expect(!pca.forceAllOff(), "write ACK without register readback is failure");
    bus.ignoreWrite = false;
    expect(pca.forceAllOff() && pca.verifyAllOff(), "all 16 FULL OFF registers verified");
    for (const auto& w:bus.writes) expect(w.addr==0x40 && w.reg==0xFD && w.value==0x10,"PCA never writes a PWM-enable value");
    for (std::size_t i = 0; i < pcaChannels; ++i) {
        auto& reg = bus.devices[pcaAddress][pcaFirstOffHigh+i*4];
        reg=0; expect(!pca.verifyAllOff(), "any single non-off channel is rejected"); reg=pcaFullOff;
    }
    bus.failRead=true; expect(!pca.verifyAllOff() && !pca.forceAllOff(),"PCA read failure not success"); bus.failRead=false;
    bus.failWrite=true; expect(!pca.forceAllOff(),"PCA write failure not success"); bus.failWrite=false;
    Mpu6050 imu(bus);
    ImuSample sample{};
    expect(!imu.begin() && !imu.detected() && !imu.read(sample), "optional MPU absence safe");
    bus.devices[0x68]={}; bus.devices[0x68][mpuWhoAmI]=0x70;
    const auto writesBefore=bus.writes.size();
    expect(!imu.begin() && bus.writes.size()==writesBefore, "unknown IMU identity never configured");
    bus.devices[0x69]={}; bus.devices[0x69][mpuWhoAmI]=mpuExpectedId;
    bus.ignoreWrite=true; expect(!imu.begin(),"MPU config readback failure rejected"); bus.ignoreWrite=false;
    expect(imu.begin() && imu.address()==0x69,"alternate I2C address supported");
    auto& regs=bus.devices[0x69];
    expect(regs[0x6B]==1 && regs[0x19]==9 && regs[0x1A]==3 && regs[0x1B]==0 && regs[0x1C]==0,"expected MPU config stored");
    putWord(regs,0x3B,-8192); putWord(regs,0x3D,0); putWord(regs,0x3F,14189);
    putWord(regs,0x41,340); putWord(regs,0x43,-131); putWord(regs,0x45,262); putWord(regs,0x47,0);
    expect(imu.read(sample), "fresh 14-byte sample");
    expect(near(sample.ax,-0.5) && near(sample.az,0.866),"signed acceleration decode");
    expect(near(sample.gx,-1) && near(sample.gy,2) && near(sample.temperatureC,37.53),"gyro/temp scaling");
    auto tilt=estimateTilt(sample);
    expect(tilt.usable && tilt.stationary && near(tilt.pitch,30) && near(tilt.roll,0),"gravity pitch estimate");
    bus.failRead=true; expect(!imu.read(sample)&&!imu.detected(),"lost IMU invalidates address"); bus.failRead=false;
    expect(!imu.read(sample),"no implicit reconnect or stale data success");
    expect(imu.begin()&&imu.read(sample),"explicit reprobe restores sampling");
    expect(signedWord(0x80,0)==-32768 && signedWord(0xFF,0xFF)==-1 && signedWord(0x7F,0xFF)==32767,"word boundaries");
    expect(!estimateTilt({}).usable,"free-fall gravity estimate rejected");
    expect(!estimateTilt({0,0,2}).usable,"excess acceleration rejected");
    expect(!estimateTilt({1,0,0}).usable,"roll singularity rejected");
    expect(!estimateTilt({std::numeric_limits<double>::quiet_NaN(),0,1}).usable,"nonfinite rejected");
    expect(!estimateTilt({0,0,1,0,0,4}).stationary,"rotation blocks calibration");
    const auto lean = estimateTilt({0,0.5,std::sqrt(.75)});
    expect(lean.usable && near(lean.roll,30) && near(lean.pitch,0),"gravity roll estimate");
    TiltReference ref;
    for (unsigned i=0;i<19;++i) ref.observe(lean);
    expect(!ref.zero(lean),"cannot zero before stable window");
    ref.observe(lean); expect(ref.zero(lean)&&ref.zeroed()&&near(ref.roll(lean),0),"relative reference works");
    expect(near(ref.roll(estimateTilt({0,0,1})),-30),"relative roll offset applied");
    ref.observe(estimateTilt({0,0,1,12})); expect(!ref.zero(lean)&&ref.quietSamples()==0,"motion resets quiet window");
    ref.reset(); expect(!ref.zeroed()&&ref.quietSamples()==0,"reprobe clears reference");
    expect(near(relativeAngle(-179,179),2),"roll wrap across 180 degrees");
    std::cout << "PASS: " << checks << " Arduino bench core checks (fake I2C)\n";
}
