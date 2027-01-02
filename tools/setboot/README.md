# SETBOOT checks

From the repository root, build SETBOOT and check its DOS COM and CP/M-86 CMD files.

```sh
make -C system/setboot test
```

The check reads both files and verifies the CMD group descriptors, base page,
embedded COM payload and padding. It then runs both under emu2 with wrong
arguments, and the CMD with BDOS versions SETBOOT does not support. It requires
Python 3 and emu2.
