#
# Licensed under the Apache License v2.0 with LLVM Exceptions.
# See https://llvm.org/LICENSE.txt for license information.
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# Copyright (c) 2026 Alan de Freitas (alandefreitas@gmail.com)
#
# Official repository: https://github.com/cppalliance/mrdocs
#

# The run commits the reference it produces, which the Corpus Transforms page
# includes. It has to run in this directory, because the transform reads
# external-docs/ relative to the run.
mrdocs_add_example(DIRECTORY . CONFIG mrdocs.yml OUTPUTS reference.adoc)
