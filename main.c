#include <stdio.h>
#include <string.h>

// gcc main.c -o imgen.exe
// to build this

int parse_int (char * number) {
    if (!number) return 0;
	
	int res = 0;
	int i = 0;

    while (1) {
        if (number[i] < '0' || number[i] > '9') break;
        res = res * 10 + number[i++] - '0';
    }
	
    switch (number[i]) {
		case 'K': case 'k': res <<= 10; break;
		case 'M': case 'm': res <<= 20; break;
		case 'G': case 'g': res <<= 30; break;
    }
	
    return res;
}

int create_img (char * path, int size) {
	
	char buf[512] = {0};
	memset(buf, 0, 512);
	
	FILE * fp = fopen(path, "wb");
	// check successful
	
	for (int i = 0; i < size / 512; i++) 
		if (fwrite(buf, 512, 1, fp) < 1) return 1;
		// check
	
	fclose(fp);
	
	return 0;
}

typedef struct __attribute__((packed)) {
	unsigned char boot[446];
	struct { // 00 00 01 10 0C 03 E0 FF 00 08 00 00 00 F8 01 00
		unsigned char status;        // 00
		unsigned char reserved_0[3]; // 00 01 10
		unsigned char type;          // 0C
		unsigned char reserved_1[3]; // 03 E0 FF
		unsigned int lba;          // 00 08 00 00
		unsigned int size;         // 00 F8 01 00
	} part[4];
	unsigned short sig;
} MBR;

typedef struct __attribute__((packed)) {
	unsigned char jump[3];          // EB 58 90
	char name[8];                   // 6D 6B 66 73 2E 66 61 74
	unsigned short bytes_per_sect;  // 00 02
	unsigned char sect_per_clust;   // 01
	unsigned short res_sect_cnt;    // 20 00
	unsigned char fat_cnt;          // 02
	unsigned short root_ent_cnt;    // 00 00
	unsigned short sect_cnt_16;     // 00 00
	unsigned char media;            // F8
	unsigned short sect_per_fat_16; // 00 00
	unsigned short sect_per_track;  // 20 00
	unsigned short head_cnt;        // 08 00
	unsigned int hidden_sect_cnt;   // 00 08 00 00
	unsigned int sect_cnt_32;       // 00 F8 01 00
	unsigned int sect_per_fat_32;   // E1 03 00 00
	unsigned short ext_flags;       // 00 00
	unsigned char minor;            // 00
	unsigned char major;            // 00
	unsigned int root_cluster;      // 02 00 00 00
	unsigned short info_sect;       // 01 00
	unsigned short copy_bpb_sector; // 06 00
	unsigned char reserved_0[12];   // 00 00 00 00 00 00 00 00 00 00 00 00
	unsigned char drive_num;        // 80
	unsigned char reserved_1;       // 00
	unsigned char boot_sig;         // 29
	unsigned int volume_id;         // 02 B3 BC A9
	char volume_label[11];          // 4E 4F 20 4E 41 4D 45 20 20 20 20
	char fs_type[8];                // 46 41 54 33 32 20 20 20
	unsigned char reserved_2[420];
	unsigned short sig;
} BPB;

typedef struct __attribute__((packed)) {
	unsigned int head_sig;
	unsigned char reserved_0[480];
	unsigned int struct_sig;
	unsigned int free_cnt;
	unsigned int next_free;
	unsigned char reserved_1[12];
	unsigned int tail_sig;
} FSI;

int disk_write (FILE * fp, unsigned char * buf, unsigned int sect) {
	if (fseek(fp, sect * 512, SEEK_SET)) return 0;
	return fwrite(buf, 512, 1, fp) < 1;
}

int write_mbr (FILE * fp, int size, int start_lba) {
	unsigned char buf[512] = {0};
	memset(buf, 0x00, 512);
	
	MBR * mbr = (MBR *)buf;
	mbr->sig = 0xAA55;
	
	mbr->part[0].status = 0x00;
	mbr->part[0].reserved_0[0] = 0x00;
	mbr->part[0].reserved_0[1] = 0x01;
	mbr->part[0].reserved_0[2] = 0x10;
	mbr->part[0].type = 0x0C;
	mbr->part[0].reserved_1[0] = 0x03;
	mbr->part[0].reserved_1[1] = 0xE0;
	mbr->part[0].reserved_1[2] = 0xFF;
	mbr->part[0].lba = start_lba;
	mbr->part[0].size = (size / 512) - start_lba;
	
	return disk_write(fp, buf, 0);
}

int write_bpb (FILE * fp, int offset) {
	unsigned char buf[512] = {0};
	memset(buf, 0x00, 512);
	
	BPB * bpb = (BPB *)buf;
	/*
	RootDirSectors = (BPB_RootEntCnt * 32) / BPB_BytePerSec
	
	Check BPB_FATSz16/32 != 0 and BPB_TotSec16/32 != 0
	
	DataSec = TotSec - (BPB_ResvdSecCnt + (BPB_NumFATs * FATSz) + RootDirSectors)
	
	CountOfClusters = DataSec / BPB_SecPerClus
	
	CountOfClusters < 4085 - FAT12
	CountOfClusters = 4085 <-> 65524 - FAT16
	CountOfClusters > 65524 - FAT32
	
	
	aligned = ((operand + (alignment - 1)) & ~(alignment - 1))
	*/
	*bpb = (BPB) {
		.jump            = { 0xEB, 0x58, 0x90 },
		.name            = { 0x6D, 0x6B, 0x66, 0x73, 0x2E, 0x66, 0x61, 0x74 }, // 'mkfs.fat'
		.bytes_per_sect  = 0x0200     ,
		.sect_per_clust  = 0x01       ,
		.res_sect_cnt    = 0x0020     , // reserved zone size
		.fat_cnt         = 02         ,
		.root_ent_cnt    = 0x0000     ,
		.sect_cnt_16     = 0x0000     ,
		.media           = 0xF8       ,
		.sect_per_fat_16 = 0x0000     ,
		.sect_per_track  = 0x0020     ,
		.head_cnt        = 0x0008     ,
		
		.hidden_sect_cnt = 0x00000800 ,
		
		.sect_cnt_32     = 0x0001F800 ,
		.sect_per_fat_32 = 0x000003E1 ,
		
		.ext_flags       = 0x0000     ,
		.minor           = 0x00       ,
		.major           = 0x00       ,
		.root_cluster    = 0x00000002 ,
		.info_sect       = 0x0001     ,
		.copy_bpb_sector = 0x0006     ,
		.reserved_0      = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
		.drive_num       = 0x80       ,
		.reserved_1      = 0x00       ,
		
		.boot_sig        = 0x29       ,
		.volume_id       = 0xA9BCB302 ,
		
		.volume_label    = { 0x4E, 0x4F, 0x20, 0x4E, 0x41, 0x4D, 0x45, 0x20, 0x20, 0x20, 0x20 },
		.fs_type         = { 0x46, 0x41, 0x54, 0x33, 0x32, 0x20, 0x20, 0x20 },
		
		.sig = 0xAA55
	};
	
	disk_write(fp, buf, 0x800 + offset);
}

int write_fsi (FILE * fp, int offset) {
	unsigned char buf[512] = {0};
	memset(buf, 0x00, 512);
	
	FSI * fsi = (FSI *)buf;
	
	*fsi = (FSI) {
		.head_sig   = 0x41615252,
		.struct_sig = 0x61417272,
		.free_cnt   = 0x0000FFF5 - 1,
		.next_free  = 0x00000002,
		.tail_sig   = 0xaa550000
	};
	
	disk_write(fp, buf, 0x801 + offset);
}

int write_fat (FILE * fp, int offset) {
	// F8 FF FF 0F  FF FF FF 0F  F8 FF FF 0F
	
	unsigned char buf[512] = {0};
	memset(buf, 0x00, 512);
	
	((unsigned int *)buf)[0] = 0x0FFFFFF8;
	((unsigned int *)buf)[1] = 0x0FFFFFFF;
	((unsigned int *)buf)[2] = 0x0FFFFFF8;
	
	disk_write(fp, buf, 0x800 + 0x20 + offset);
}

int m_align(int addr, int alignment) {
	return (addr + (alignment - 1)) & ~(alignment - 1);
}

int main () {
	
	char * path = "disk.img";
	int size = 0x4000000; // parse_int("16MB");
	
	if (create_img(path, size) == 1) {
		printf("Failed to create image. Not success...");
		return 0;
	}
	
	FILE * fp = fopen(path, "rb+");
	
	if (write_mbr(fp, size, 0x800) == 1) ; // not success
	write_bpb(fp, 0);
	write_fsi(fp, 0);
	write_bpb(fp, 6);
	write_fsi(fp, 6);
	write_fat(fp, 0);
	write_fat(fp, 0x3E1);
	
	fclose(fp);
	
	printf("Success!");
	return 0;
}

