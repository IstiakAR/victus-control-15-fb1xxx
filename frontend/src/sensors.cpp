#include "sensors.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>

namespace {
std::string strip_unit(const std::string &value) {
	std::string text = value;
	size_t pos = text.find(" C");
	if (pos != std::string::npos)
		text = text.substr(0, pos);
	while (!text.empty() && (text.back() == ' ' || text.back() == '\t'))
		text.pop_back();
	return text;
}

std::string friendly_sensor_name(const std::string &name) {
	std::string lower = name;
	std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) {
		return static_cast<char>(std::tolower(c));
	});

	if (lower == "k10temp" || lower == "tctl" || lower.find("k10temp") != std::string::npos || lower.find("tctl") != std::string::npos)
		return "Tctl (AMD CPU)";
	if (lower.find("nvidia") != std::string::npos || lower.find("nouveau") != std::string::npos)
		return "GPU (NVIDIA)";
	if (lower == "amdgpu" || lower == "edge" || lower.find("amdgpu") != std::string::npos || lower.find("radeon") != std::string::npos)
		return "edge (AMD iGPU)";
	if (lower.find("mt7921") != std::string::npos)
		return "mt7921 (Wi-Fi)";
	if (lower.find("spd5118") != std::string::npos)
		return "spd5118 (RAM)";
	if (lower == "nvme" || lower == "composite" || lower.find("nvme") != std::string::npos)
		return "Composite (SSD)";
	if (lower.find("acpitz") != std::string::npos)
		return "acpitz (ACPI)";
	return name;
}

int sensor_priority(const std::string &name) {
	std::string lower = name;
	std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) {
		return static_cast<char>(std::tolower(c));
	});
	if (lower.find("k10temp") != std::string::npos || lower.find("tctl") != std::string::npos)
		return 0;
	if (lower.find("amdgpu") != std::string::npos || lower.find("radeon") != std::string::npos || lower == "edge")
		return 1;
	if (lower.find("nvidia") != std::string::npos || lower.find("nouveau") != std::string::npos)
		return 2;
	if (lower.find("nvme") != std::string::npos || lower.find("composite") != std::string::npos)
		return 3;
	if (lower.find("spd5118") != std::string::npos)
		return 4;
	if (lower.find("mt7921") != std::string::npos)
		return 5;
	if (lower.find("acpitz") != std::string::npos)
		return 6;
	return 10;
}
} // namespace

VictusSensorControl::VictusSensorControl(std::shared_ptr<VictusSocketClient> client)
    : socket_client(client)
{
	sensors_page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(sensors_page, "page-container");

	GtkWidget *card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
	gtk_widget_add_css_class(card, "card");

	GtkWidget *header = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	gtk_widget_set_hexpand(header, TRUE);

	GtkWidget *title = gtk_label_new("Temperatures");
	gtk_widget_add_css_class(title, "card-title");
	gtk_widget_set_halign(title, GTK_ALIGN_START);
	gtk_widget_set_hexpand(title, TRUE);
	gtk_box_append(GTK_BOX(header), title);

	copy_all_button = gtk_button_new_from_icon_name("edit-copy-symbolic");
	gtk_widget_add_css_class(copy_all_button, "copy-btn");
	gtk_widget_set_tooltip_text(copy_all_button, "Copy all temperatures");
	gtk_widget_set_valign(copy_all_button, GTK_ALIGN_CENTER);
	g_signal_connect(copy_all_button, "clicked", G_CALLBACK(on_copy_all_clicked), this);
	gtk_box_append(GTK_BOX(header), copy_all_button);

	gtk_box_append(GTK_BOX(card), header);

	GtkWidget *tile = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(tile, "sensor-tile");
	sensors_label = gtk_label_new("N/A");
	gtk_widget_add_css_class(sensors_label, "sensor-value");
	gtk_widget_set_halign(sensors_label, GTK_ALIGN_START);
	gtk_label_set_xalign(GTK_LABEL(sensors_label), 0.0f);
	gtk_label_set_selectable(GTK_LABEL(sensors_label), TRUE);
	gtk_label_set_wrap(GTK_LABEL(sensors_label), FALSE);
	gtk_box_append(GTK_BOX(tile), sensors_label);
	gtk_box_append(GTK_BOX(card), tile);

	gtk_box_append(GTK_BOX(sensors_page), card);

	update_temperatures();

	g_timeout_add_seconds(2, [](gpointer data) -> gboolean {
		static_cast<VictusSensorControl *>(data)->update_temperatures();
		return G_SOURCE_CONTINUE;
	}, this);
}

GtkWidget *VictusSensorControl::get_page()
{
	return sensors_page;
}

void VictusSensorControl::on_copy_all_clicked(GtkButton *button, gpointer user_data)
{
	auto *self = static_cast<VictusSensorControl *>(user_data);
	if (!self || !self->sensors_label)
		return;
	const char *text = gtk_label_get_text(GTK_LABEL(self->sensors_label));
	if (!text || *text == '\0' || std::string(text) == "N/A")
		return;
	GdkClipboard *clipboard = gdk_display_get_clipboard(gdk_display_get_default());
	gdk_clipboard_set_text(clipboard, text);
	gtk_widget_set_tooltip_text(GTK_WIDGET(button), "Copied");
	g_timeout_add(900, [](gpointer data) -> gboolean {
		GtkWidget *btn = GTK_WIDGET(data);
		if (GTK_IS_WIDGET(btn))
			gtk_widget_set_tooltip_text(btn, "Copy all temperatures");
		return G_SOURCE_REMOVE;
	}, button);
}

void VictusSensorControl::update_temperatures()
{
	auto response = socket_client->send_command_async(GET_TEMPERATURES);
	std::string result = response.get();

	if (result.find("ERROR") != std::string::npos) {
		gtk_label_set_text(GTK_LABEL(sensors_label), "N/A");
		return;
	}

	struct Item { std::string name; std::string value; };
	std::vector<Item> items;
	std::istringstream stream(result);
	std::string line;
	while (std::getline(stream, line)) {
		if (line.empty())
			continue;
		size_t separator = line.find('=');
		if (separator == std::string::npos)
			continue;
		items.push_back({line.substr(0, separator), strip_unit(line.substr(separator + 1))});
	}

	bool has_nvme_composite = false;
	for (const auto &item : items) {
		std::string lower = item.name;
		std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) {
			return static_cast<char>(std::tolower(c));
		});
		if (lower == "composite" || lower.find("nvme") != std::string::npos)
			has_nvme_composite = true;
	}

	std::vector<Item> filtered;
	filtered.reserve(items.size());
	for (const auto &item : items) {
		std::string lower = item.name;
		std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) {
			return static_cast<char>(std::tolower(c));
		});
		if (has_nvme_composite && lower.rfind("sensor ", 0) == 0)
			continue;
		filtered.push_back(item);
	}

	std::sort(filtered.begin(), filtered.end(), [](const Item &a, const Item &b) {
		int pa = sensor_priority(a.name);
		int pb = sensor_priority(b.name);
		if (pa != pb)
			return pa < pb;
		return friendly_sensor_name(a.name) < friendly_sensor_name(b.name);
	});

	std::ostringstream out;
	bool first = true;
	for (const auto &item : filtered) {
		if (!first)
			out << "\n";
		out << friendly_sensor_name(item.name) << "  " << item.value << " °C";
		first = false;
	}

	std::string text = out.str();
	gtk_label_set_text(GTK_LABEL(sensors_label), text.empty() ? "N/A" : text.c_str());
}
