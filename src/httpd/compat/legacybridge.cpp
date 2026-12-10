//=============================================================================
// See legacybridge.h.
//=============================================================================

#include "httpd/compat/legacybridge.h"

#include "httpd/compat/controlapi.h"
#include "httpd/compat/neutrinoapi.h"

namespace httpd
{
namespace compat
{

void realDispatch(CyhookHandler &hh)
{
	// Function-local, not namespace-level: constructed on the first request
	// that actually reaches this function, which is never, on a host with no
	// CNeutrinoAPI behind it. A namespace-level instance would need a
	// constructor to run before main and would run it in every program that
	// links this object, including one that has nothing for it to talk to.
	static CNeutrinoAPI neutrinoAPI;
	static CControlAPI api(&neutrinoAPI);

	// init() fills in the plugin folders /control/exec runs scripts from,
	// once; the handlers Execute() dispatches to read them.
	api.init(&hh);
	api.Execute(&hh);
}

} // namespace compat
} // namespace httpd
