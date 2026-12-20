"""Regression for a QEMU serial read split in the middle of a process ID."""
import codecs
import os
from types import SimpleNamespace
import unittest

from guest import Guest


class SerialReader(unittest.TestCase):
    def test_partial_pid_does_not_match(self):
        message = 'filter calc.nex  pid 16384'
        for split in range(len(message) - 4, len(message) + 1):
            with self.subTest(split=split):
                # Give the real serial reader a prefix it has already read and a pipe
                # with the next read, including the CRLF used by the guest console.
                reader, writer = os.pipe()
                with os.fdopen(reader, 'rb') as stream, os.fdopen(writer, 'wb') as out:
                    out.write((message[split:] + '\r\nnx> ').encode())
                    out.flush()
                    guest = Guest.__new__(Guest)
                    guest.log, guest.pos = message[:split], 0
                    guest.decoder = codecs.getincrementaldecoder('utf-8')()
                    guest.p = SimpleNamespace(stdout=stream)
                    self.assertEqual(guest.filter_pid('calc.nex'), '16384')
                    self.assertEqual(guest.log[guest.pos:], 'nx> ')


if __name__ == '__main__':
    unittest.main()
