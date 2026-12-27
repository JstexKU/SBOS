/* SPDX-License-Identifier: MIT */

#include "sbos.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    struct sbos_digests trusted = {
        .kernel =
            "a8706db33ece0cf5ac03fa52093887ac6"
            "194f71eb50f84e5744a85e8971d346e",
        .initrd =
            "feb8535849a5f82743960ce83b4f6695"
            "c42bf3339c191c7ee8b08bdac1f0b47e",
        .dtb =
            "8e54f6cc8a8fda840fb748055d7ae950"
            "1985ad4270ac0b8a5c776a382ccdcee9"
    };

    assert(!sbos_digest_cmdline(
        "rootwait ro", trusted.cmdline));

    struct sbos_digests actual = trusted;

    assert(sbos_digests_match(&actual, &trusted));
    puts("Matching profile: PASS");

    actual.kernel[0] = 48;
    assert(!sbos_digests_match(&actual, &trusted));
    puts("Modified kernel rejection: PASS");

    actual = trusted;
    actual.initrd[0] = 48;
    assert(!sbos_digests_match(&actual, &trusted));
    puts("Modified initramfs rejection: PASS");

    actual = trusted;
    actual.dtb[0] = 48;
    assert(!sbos_digests_match(&actual, &trusted));
    puts("Modified DTB rejection: PASS");

    actual = trusted;

    assert(!sbos_digest_cmdline(
        "rootwait rw", actual.cmdline));

    assert(!sbos_digests_match(&actual, &trusted));
    puts("Modified command line rejection: PASS");

    actual = trusted;
    actual.kernel[0] = 122;

    assert(!sbos_digests_match(&actual, &actual));
    puts("Malformed digest rejection: PASS");

    assert(!sbos_digests_match(NULL, &trusted));
    assert(!sbos_digests_match(&trusted, NULL));

    puts("Missing profile rejection: PASS");

    puts("Trusted profile tests: PASS");

    return 0;
}
