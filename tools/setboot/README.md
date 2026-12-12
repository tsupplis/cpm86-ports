# SETBOOT binary checks

From the repository root, build SETBOOT and compare its DOS COM and CP/M-86 CMD files.

```sh
make -C system/setboot
python3 tools/setboot/test_setboot.py
```

The check reads both files and verifies the CMD group descriptors, base page,
embedded COM payload and padding. It requires Python 3.
