path_prefix = "data/ryzen-single/128";
percentile = 50;

colors = [
"#1b9e77";
"#d95f02";
"#7570b3";
"#e7298a";
"#66a61e";
];

modes = ["m", "p", "t", "x", "c"];
labels = {'ipc shm spinlock', 'ipc sockpair', 'threads shm spinlock', 'threads semaphores', 'threads mutex+condvar'};
handles = zeros(size(modes, 2), 1);

clf; hold on;
figure(1);
medians = [];

for m = 1:size(modes, 2)
  d = strcat(path_prefix, "/mode_", modes(m), "/");

  files = ls(d);
  local_medians = [];
  for i = 1:size(files, 1)
    if endsWith(files(i, :), "0.txt")
      left = csvread(strcat(d, files(i, :)));
      right = csvread(strcat(d, strrep(files(i, :), "0.txt", "1.txt")));
      [ipc, proc, slr, srl] = parse_data(left, right, percentile);
      handles(m) = plot(sort(slr), "Color", colors(m,:), "LineWidth", 2);
      handles(m) = plot(sort(srl), "Color", colors(m,:), "LineWidth", 2);
      local_medians = [local_medians, ipc];
    end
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
