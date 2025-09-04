#ifndef KUBERNETES_ROUTES_H
#define KUBERNETES_ROUTES_H

#include <crow.h>

void init_kubernetes_endpoints(crow::SimpleApp&);

#endif // KUBERNETES_ROUTES_H