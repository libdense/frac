# Idempotent Softspace cavity kernel module & snapshot directory provisioning for Omarchy (`frac`)
if [[ -d $OMARCHY_PATH/frac/kernel/softspace_cavity ]]; then
  if omarchy-cmd-present dkms && [[ ! -d /usr/src/softspace-cavity-0.4.0 ]]; then
    sudo cp -r "$OMARCHY_PATH/frac/kernel/softspace_cavity" /usr/src/softspace-cavity-0.4.0
    sudo dkms add -m softspace-cavity -v 0.4.0 || true
    sudo dkms build -m softspace-cavity -v 0.4.0 || true
    sudo dkms install -m softspace-cavity -v 0.4.0 || true
  fi
fi
