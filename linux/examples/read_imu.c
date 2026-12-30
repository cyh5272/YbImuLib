// SPDX-License-Identifier: GPL-2.0
/* Userspace decoder for little-endian ARM64 Linux. */
#include <stdint.h>
#include <stdio.h>
#include <unistd.h>

static int read_hex(const char *name, void *dst, size_t size)
{
	unsigned char *bytes = dst;
	FILE *fp = fopen(name, "r");

	if (!fp) {
		perror(name);
		return -1;
	}
	for (size_t i = 0; i < size; i++) {
		if (fscanf(fp, "%2hhx", &bytes[i]) != 1) {
			fprintf(stderr, "%s: read failed or incomplete frame\n", name);
			fclose(fp);
			return -1;
		}
	}
	fclose(fp);
	return 0;
}

int main(int argc, char **argv)
{
	const double rad = 3.141592653589793 / 180;
	const double scale[] = { 16, 2000 * rad, 800 };
	const char *labels[] = { "accel(g)", "gyro(rad/s)", "mag" };
	int16_t raw[9];
	float q[4], e[3], b[4];
	int failed = 0;

	if (argc != 2 || chdir(argv[1])) {
		fprintf(stderr, "Usage: %s /sys/.../ybimu\n", argv[0]);
		return 1;
	}
	if (!read_hex("raw", raw, sizeof(raw))) {
		for (int i = 0; i < 3; i++) {
			printf("%s:", labels[i]);
			for (int j = 0; j < 3; j++)
				printf(" %.6f", raw[3*i+j] * scale[i] / 32767);
			puts("");
		}
	} else {
		failed = 1;
	}
	if (!read_hex("quaternion", q, sizeof(q)))
		printf("quat: %f %f %f %f\n", q[0], q[1], q[2], q[3]);
	else
		failed = 1;
	if (!read_hex("euler", e, sizeof(e)))
		printf("roll pitch yaw(deg): %f %f %f\n", e[0]/rad, e[1]/rad, e[2]/rad);
	else
		failed = 1;
	if (!read_hex("baro", b, sizeof(b)))
		printf("height temp pressure contrast: %.2f %.2f %.5f %.5f\n",
		       b[0], b[1], b[2], b[3]);
	else
		failed = 1;
	return failed;
}
