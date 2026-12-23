#ifndef SENSORS_HPP
#define SENSORS_HPP

#include <gtk/gtk.h>
#include <memory>
#include <string>

#include "socket.hpp"

class VictusSensorControl
{
public:
	GtkWidget *sensors_page;

	VictusSensorControl(std::shared_ptr<VictusSocketClient> client);

	GtkWidget *get_page();

private:
	GtkWidget *sensors_label;
	GtkWidget *copy_all_button = nullptr;

	std::shared_ptr<VictusSocketClient> socket_client;

	void update_temperatures();
	static void on_copy_all_clicked(GtkButton *button, gpointer user_data);
};

#endif // SENSORS_HPP
