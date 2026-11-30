/* Minimal USBPcap reader: dump the payload bytes of bulk transfers from a
 * capture file.  All offsets are checked against caplen before use, and the
 * 32-bit length field is assembled byte-by-byte so neither unaligned access
 * nor host byte order can corrupt the result. */
#include <stdio.h>
#include <stdint.h>

#include <pcap.h>

/* USBPcap header layout (little endian). */
#define USBPCAP_MIN_HEADER 0x40u
#define USBPCAP_DATA_LENGTH_OFFSET 0x24u
#define USBPCAP_DATA_OFFSET 0x40u

static const unsigned char OUTPUT = 0;
static const unsigned char INPUT = 1;
static const unsigned char BULK_TRANSFER = 0x03;
static const unsigned char URB_SUBMITTED = 0x53;
static const unsigned char URB_COMPLETED = 0x43;

static uint32_t read_le32(const unsigned char *p)
{
	return (uint32_t)p[0] |
	       ((uint32_t)p[1] << 8) |
	       ((uint32_t)p[2] << 16) |
	       ((uint32_t)p[3] << 24);
}

static void dump_payload(const unsigned char *packet, uint32_t data_length)
{
	for (uint32_t i = 0; i < data_length; i++)
		printf("%02X ", packet[USBPCAP_DATA_OFFSET + i]);
	printf("\n");
}

int main(int argc, char **argv)
{
	pcap_t *handle;
	char errbuf[PCAP_ERRBUF_SIZE];
	const unsigned char *packet;
	struct pcap_pkthdr header;

	if (argc < 2) {
		printf("Usage: %s <PCAPFILE>\n", argv[0]);
		return 0;
	}

	handle = pcap_open_offline(argv[1], errbuf);
	if (handle == NULL) {
		fprintf(stderr, "Couldn't open capture: %s\n", errbuf);
		return 2;
	}

	while ((packet = pcap_next(handle, &header)) != NULL) {
		unsigned char packet_type, endpoint, dir, transfer_type;
		uint32_t data_length;

		/* A truncated capture must never be read past its caplen. */
		if (header.caplen < USBPCAP_MIN_HEADER)
			continue;

		packet_type = packet[0x08];
		transfer_type = packet[0x09];
		endpoint = packet[0x0A];
		dir = (endpoint & 0x80) ? INPUT : OUTPUT;
		endpoint &= 0x0f;

		if (transfer_type != BULK_TRANSFER)
			continue;

		/* Ignore submissions without data and completions echoing it. */
		if ((packet_type == URB_SUBMITTED && dir == INPUT) ||
		    (packet_type == URB_COMPLETED && dir == OUTPUT))
			continue;

		data_length = read_le32(packet + USBPCAP_DATA_LENGTH_OFFSET);
		/* Reject a bogus length rather than reading beyond the packet. */
		if (data_length > header.caplen - USBPCAP_DATA_OFFSET)
			continue;

		if (dir == OUTPUT) {
			printf("OUTPUT ");
			dump_payload(packet, data_length);
		} else if (endpoint != 3) {
			printf("IN ");
			dump_payload(packet, data_length);
		} else {
			printf("FRAME\n");
		}
	}

	pcap_close(handle);
	return 0;
}
