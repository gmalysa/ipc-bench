path_prefix = "data/ryzen-isolate/8192";

colors = [
"#1b9e77";
"#d95f02";
"#7570b3";
"#e7298a";
"#66a61e";
];

modes = ["m", "p", "t", "x", "c"];
labels = {'shm atomic ipc', 'sockpair ipc', 'shm atomic threads', 'sema threads', 'condvar threads'};
handles = zeros(size(modes, 2), 1);

clf; hold on;
figure(1);
medians = [];

for m = 1:size(modes, 2)
  d = strcat(path_prefix, "/mode_", modes(m), "/");

  files = ls(d);
  local_medians = zeros(1, size(files, 1));
  for i = 1:size(files, 1)
    data = csvread(strcat(d, files(i, :)));
    handles(m) = plot(sort(data), "Color", colors(m,:), "LineWidth", 2);
    local_medians(1, i) = median(sort(data));
  end
  medians = [medians; local_medians];
end

title('Processing Time inverse-CDF (fixed size buffer)', 'FontSize', 16);
xlabel('Sample', 'FontSize', 14);
ylabel('Iteration Time (ns)', 'FontSize', 14);
L = legend(handles, labels);
set(L, 'FontSize', 13);
grid on; grid minor;

mean(medians, 2)
