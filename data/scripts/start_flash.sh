#!/bin/sh

# kill start script first to ignore neutrino's exit codes
killall neutrino.sh

# run shutdown routine
/etc/init.d/rcK
