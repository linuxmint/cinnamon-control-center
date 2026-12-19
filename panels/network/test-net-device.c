/* -*- Mode: C; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 8 -*-
 *
 * Licensed under the GNU General Public License Version 2
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include "config.h"

#include <gtk/gtk.h>
#include <NetworkManager.h>

#include "net-device-ethernet.h"
#include "net-device-wifi.h"

#define EXIT_SKIP 77

typedef struct {
        GType (*net_type) (void);
        GType (*nm_type)  (void);
        const char *signal;
} TestCase;

/*
 * The NMClient outlives the devices: when NetworkManager restarts, the panel
 * drops its devices and the same client then announces the connections again.
 * A handler which is still connected at that point runs on freed memory.
 */
static void
test_handler_dropped_with_device (gconstpointer user_data)
{
        const TestCase *test = user_data;
        NMClient *client;
        NMDevice *nm_device;
        GObject *device;
        gpointer stale;
        guint signal_id;

        /* never initialized, so this doesn't need a running NetworkManager */
        client = g_object_new (NM_TYPE_CLIENT, NULL);
        signal_id = g_signal_lookup (test->signal, NM_TYPE_CLIENT);
        g_assert_cmpuint (signal_id, !=, 0);

        nm_device = g_object_new (test->nm_type (), NULL);

        device = g_object_new (test->net_type (),
                               "removable", FALSE,
                               "client", client,
                               "nm-device", nm_device,
                               "id", "test-device",
                               NULL);
        stale = device;

        /* make sure we are looking for the right thing */
        g_assert_cmpuint (g_signal_handler_find (client,
                                                 G_SIGNAL_MATCH_ID | G_SIGNAL_MATCH_DATA,
                                                 signal_id, 0, NULL, NULL, stale), !=, 0);

        g_object_add_weak_pointer (device, (gpointer *) &device);
        g_object_unref (device);
        g_assert_null (device);

        g_assert_cmpuint (g_signal_handler_find (client,
                                                 G_SIGNAL_MATCH_ID | G_SIGNAL_MATCH_DATA,
                                                 signal_id, 0, NULL, NULL, stale), ==, 0);

        g_object_unref (nm_device);
        g_object_unref (client);
}

int
main (int argc, char **argv)
{
        static const TestCase wifi_added = {
                net_device_wifi_get_type, nm_device_wifi_get_type, NM_CLIENT_CONNECTION_ADDED
        };
        static const TestCase wifi_removed = {
                net_device_wifi_get_type, nm_device_wifi_get_type, NM_CLIENT_CONNECTION_REMOVED
        };
        static const TestCase ethernet_added = {
                net_device_ethernet_get_type, nm_device_ethernet_get_type, NM_CLIENT_CONNECTION_ADDED
        };
        static const TestCase ethernet_removed = {
                net_device_ethernet_get_type, nm_device_ethernet_get_type, NM_CLIENT_CONNECTION_REMOVED
        };

        g_test_init (&argc, &argv, NULL);

        if (!gtk_init_check (&argc, &argv)) {
                g_printerr ("No display available, skipping\n");
                return EXIT_SKIP;
        }

        g_test_add_data_func ("/network/wifi/connection-added", &wifi_added,
                              test_handler_dropped_with_device);
        g_test_add_data_func ("/network/wifi/connection-removed", &wifi_removed,
                              test_handler_dropped_with_device);
        g_test_add_data_func ("/network/ethernet/connection-added", &ethernet_added,
                              test_handler_dropped_with_device);
        g_test_add_data_func ("/network/ethernet/connection-removed", &ethernet_removed,
                              test_handler_dropped_with_device);

        return g_test_run ();
}
