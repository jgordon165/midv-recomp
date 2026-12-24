// The link between cabinets (src/machine/vunit_comm.h) for hosts without its transport: there is none, so start() fails
// and the machine, which asks active() before it uses the link, runs as a cabinet alone.
#include "machine/vunit_comm.h"

struct DatagramReader::Impl {};
DatagramReader::DatagramReader() {}
DatagramReader::~DatagramReader() = default;
void DatagramReader::start(uintptr_t) {}
void DatagramReader::stop() {}
void DatagramReader::take(std::vector<Datagram> &out) { out.clear(); }

VunitComm::VunitComm() = default;
VunitComm::~VunitComm() = default;
void VunitComm::reset() {}
void VunitComm::set_linktype(uint8_t linktype) { m_linktype = linktype; }
uint32_t VunitComm::data_r() { return 0; }
void VunitComm::data_w(uint32_t) {}
uint32_t VunitComm::flags_r() { return 0; }
void VunitComm::flags_w(uint32_t) {}
bool VunitComm::start(bool, const std::string &, int, std::string &error) { error = "this build has no link between cabinets"; return false; }
void VunitComm::stop() {}
VunitComm::Status VunitComm::status() const { return {}; }
void VunitComm::start_ready() {}
void VunitComm::start_now() {}
void VunitComm::raw_send(const uint8_t *, size_t) {}
bool VunitComm::raw_recv(std::array<uint8_t, 0x300> &) { return false; }
void VunitComm::check_sockets() {}
