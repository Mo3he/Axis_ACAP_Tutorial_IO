# Third-party notices

The lesson packages (`.eap`) contain only code from this repository. They link at run time against libraries that are part of AXIS OS (GLib, GIO, libcurl, Jansson, axevent, axparameter), which are not distributed here.

## Used to build the lessons

| Component | License | Use |
| --- | --- | --- |
| [AXIS ACAP Native SDK](https://github.com/AxisCommunications/acap-native-sdk) container image | Axis license terms | Compiler, libraries and `acap-build`, downloaded at build time |

## Used to build the website (development only, not distributed)

| Component | License |
| --- | --- |
| [marked](https://github.com/markedjs/marked) | MIT |
| [Playwright](https://github.com/microsoft/playwright) | Apache-2.0 |
| [sharp](https://github.com/lovell/sharp) | Apache-2.0 |

## References

The lesson code was written for this tutorial. The VAPIX calls from inside the app follow the [ACAP Native SDK `vapix` example](https://github.com/AxisCommunications/acap-native-sdk-examples/tree/main/vapix) (Apache-2.0) and Axis's [VAPIX access for ACAP applications](https://developer.axis.com/acap/how-to-guides/VAPIX-access-for-ACAP-applications/); the requests follow the [I/O port management API](https://developer.axis.com/vapix/network-video/io-port-management/).
