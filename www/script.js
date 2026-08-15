document.addEventListener("DOMContentLoaded", function () {
    const links = document.querySelectorAll("nav a");
    const path = window.location.pathname.split("/").pop() || "index.html";

    links.forEach(function (link) {
        if (link.getAttribute("href") === path) {
            link.classList.add("active");
        }
    });
});
